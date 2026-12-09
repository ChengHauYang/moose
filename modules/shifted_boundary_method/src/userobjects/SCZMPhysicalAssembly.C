//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCZMPhysicalAssembly.h"
#include "NonlinearSystemBase.h"
#include "MooseVariableFieldBase.h"
#include "CohesiveZoneModelTools.h"
#include "libmesh/elem.h"
#include "libmesh/mesh_base.h"
#include <fstream>

registerMooseObject("ShiftedBoundaryMethodApp", SCZMPhysicalAssembly);

namespace
{
SCZM::PhysicalQuadrature
readGeometry(const FileName & path)
{
  std::ifstream in(path);
  if (!in)
    mooseError("Cannot open physical SCZM geometry ", path);
  return SCZM::PhysicalQuadrature(in);
}
}

InputParameters
SCZMPhysicalAssembly::validParams()
{
  auto p = GeneralUserObject::validParams();
  p += TaggingInterface::validParams();
  p.addClassDescription(
      "Integrates physical bulk and cohesive virtual work on grainwise master DOFs.");
  p.addRequiredParam<FileName>("geometry",
                               "Precomputed physical quadrature and grainwise extension.");
  p.addRequiredParam<std::vector<NonlinearVariableName>>(
      "displacements", "Two plane-strain or three spatial displacement components.");
  p.addRangeCheckedParam<Real>("young_modulus", "young_modulus>0", "Young's modulus.");
  p.addRangeCheckedParam<Real>(
      "poissons_ratio", "poissons_ratio>-1 & poissons_ratio<0.5", "Poisson's ratio.");
  p.addRequiredRangeCheckedParam<Real>(
      "normal_stiffness", "normal_stiffness>=0", "Normal cohesive spring stiffness.");
  p.addRequiredRangeCheckedParam<Real>(
      "tangential_stiffness", "tangential_stiffness>=0", "Tangential cohesive spring stiffness.");
  p.addParam<bool>(
      "finite_strain",
      false,
      "Use total Lagrangian neo-Hookean elasticity and the deformed cohesive surface.");
  p.addParam<bool>("volumetric_locking_correction",
                   false,
                   "Average the deformation gradient on each physical grain-cell intersection.");
  p.addParam<bool>("use_kokkos",
                   false,
                   "Evaluate quadrature and tangents in the Kokkos default execution space.");
  p.addParam<FileName>("crystal_model",
                       "NEML2 multiplicative crystal model deck or compiled artifact.");
  p.addParam<bool>("crystal_eager", true, "Use the eager NEML2 runtime for the crystal deck.");
  p.addParam<std::string>("crystal_device",
                          "Torch device for the crystal constitutive batch. Defaults to the "
                          "assembly execution device.");
  p.addParam<std::vector<RealVectorValue>>("grain_orientations",
                                           {},
                                           "Modified Rodrigues orientations ordered by grain ID "
                                           "starting at one. The default is identity.");
  auto & flag = p.set<ExecFlagEnum>("execute_on", true);
  flag.addAvailableFlags(EXEC_PRE_KERNELS);
  flag = EXEC_PRE_KERNELS;
  return p;
}

SCZMPhysicalAssembly::SCZMPhysicalAssembly(const InputParameters & p)
  : GeneralUserObject(p),
    TaggingInterface(this),
    _system(_fe_problem.getNonlinearSystemBase(0)),
    _geometry(readGeometry(getParam<FileName>("geometry"))),
    _history(declareRestartableData<std::vector<Real>>("accepted_crystal_state")),
    _older_history(declareRestartableData<std::vector<Real>>("previous_crystal_state")),
    _history_time(declareRestartableData<Real>("accepted_crystal_time", _fe_problem.timeOld())),
    _older_time(declareRestartableData<Real>("previous_crystal_time", _fe_problem.timeOld()))
{
  const auto & vars = getParam<std::vector<NonlinearVariableName>>("displacements");
  if (vars.size() != _geometry.dimension ||
      std::set<NonlinearVariableName>(vars.begin(), vars.end()).size() != vars.size())
    paramError("displacements", "Supply one scalar variable per reference dimension.");
  for (auto i : index_range(vars))
  {
    const auto & var = _system.getVariable(0, vars[i]);
    if (var.feType().order != libMesh::FIRST || var.feType().family != libMesh::LAGRANGE ||
        var.fieldType() != Moose::VarFieldType::VAR_FIELD_STANDARD)
      paramError("displacements",
                 "Expected scalar first-order Lagrange variables on master nodes.");
    _variable[i] = var.number();
  }
  if (!isParamValid("crystal_model") &&
      !(isParamValid("young_modulus") && isParamValid("poissons_ratio")))
    paramError("young_modulus", "Specify both elastic constants or supply a crystal model.");
  const auto e = isParamValid("crystal_model") ? 0. : getParam<Real>("young_modulus");
  const auto nu = isParamValid("crystal_model") ? 0. : getParam<Real>("poissons_ratio");
  _law = {getParam<bool>("finite_strain"),
          e / (2 * (1 + nu)),
          e * nu / ((1 + nu) * (1 - 2 * nu)),
          getParam<Real>("normal_stiffness"),
          getParam<Real>("tangential_stiffness")};
  _system.addExtraSparsityCallback([this](auto & graph, auto & diag, auto & off)
                                   { augment(graph, diag, off); });
}

void
SCZMPhysicalAssembly::locateMasters()
{
  if (!_master_dofs.empty())
    return;
  using Key = std::pair<subdomain_id_type, SCZM::Vec3>;
  std::map<Key, std::size_t> ordinal;
  for (auto i : index_range(_geometry.masters))
    ordinal.emplace(Key{_geometry.masters[i].grain, _geometry.masters[i].position}, i);
  // Each node owner publishes its three algebraic DOFs once. The patch owner may
  // lie outside the default one-element ghost layer of some extension masters.
  std::map<std::size_t, const Node *> owned;
  for (const auto * el : _fe_problem.mesh().getMesh().active_element_ptr_range())
  {
    if (el->dim() != _geometry.dimension)
      mooseError("Background and physical SCZM dimensions must agree.");
    for (const auto i : make_range(el->n_vertices()))
    {
      const auto * node = el->node_ptr(i);
      if (node->processor_id() != processor_id())
        continue;
      const SCZM::Vec3 x{(*node)(0), (*node)(1), (*node)(2)};
      const auto pos = ordinal.find({el->subdomain_id(), x});
      if (pos == ordinal.end())
        mooseError("A master node is missing from the quadrature geometry.");
      const auto [it, inserted] = owned.emplace(pos->second, node);
      if (!inserted && it->second != node)
        mooseError("Duplicate master in one grain.");
    }
  }
  std::vector<std::array<dof_id_type, 6>> records;
  for (const auto & [index, node] : owned)
    records.push_back(
        {index,
         node->id(),
         processor_id(),
         node->dof_number(_system.number(), _variable[0], 0),
         node->dof_number(_system.number(), _variable[1], 0),
         _geometry.dimension == 3 ? node->dof_number(_system.number(), _variable[2], 0) : 0});
  comm().allgather(records);
  if (records.size() != ordinal.size())
    mooseError("Mesh and physical quadrature differ in master count.");
  _owner.assign(ordinal.size(), libMesh::DofObject::invalid_processor_id);
  _master_dofs.resize(ordinal.size());
  std::set<dof_id_type> unique;
  for (const auto & rec : records)
  {
    if (_owner[rec[0]] != libMesh::DofObject::invalid_processor_id || !unique.insert(rec[1]).second)
      mooseError("Physical grains require distinct master nodes.");
    _owner[rec[0]] = rec[2];
    _master_dofs[rec[0]] = {rec[3], rec[4], rec[5]};
  }
}

void
SCZMPhysicalAssembly::augment(libMesh::SparsityPattern::Graph & graph,
                              std::vector<dof_id_type> & diag,
                              std::vector<dof_id_type> & off)
{
  locateMasters();
  const auto & map = _system.dofMap();
  const auto first = map.first_dof(), end = map.end_dof();
  for (const auto & patch : _geometry.patches)
  {
    std::vector<dof_id_type> ids;
    for (auto m : patch.masters)
      ids.insert(ids.end(), _master_dofs[m].begin(), _master_dofs[m].begin() + _geometry.dimension);
    for (auto row : ids)
      if (first <= row && row < end)
      {
        auto i = row - first;
        auto & cols = graph[i];
        for (auto col : ids)
        {
          const auto pos = std::lower_bound(cols.begin(), cols.end(), col);
          if (pos != cols.end() && *pos == col)
            continue;
          cols.insert(pos, col);
          if (first <= col && col < end)
            diag[i] = std::min(end - first, diag[i] + 1);
          else
            off[i] = std::min(map.n_dofs() - (end - first), off[i] + 1);
        }
      }
  }
}

void
SCZMPhysicalAssembly::initialSetup()
{
  TIME_SECTION("preparePhysicalBatches", 3);
  locateMasters();
  const auto avg = getParam<bool>("volumetric_locking_correction");
  std::map<unsigned, unsigned> compact;
  for (auto & p : _geometry.patches)
  {
    // Release setup data on each rank after packing its owned stencils. Sparsity
    // setup still uses the master ordinals of all patches.
    auto points = std::move(p.points);
    auto shapes = std::move(p.shapes);
    auto means = std::move(p.mean_gradient);
    // Each physical patch is integrated exactly once, including when its masters span ranks.
    if (_owner[p.masters.front()] != processor_id())
      continue;
    auto & ids = _patch_dofs.emplace_back();
    SCZM::PhysicalWorkPoint point{};
    point.first_master = _batch.master.size();
    point.first_row = _batch.rows;
    point.first_matrix = _batch.entries;
    point.components = _geometry.dimension;
    point.width = p.masters.size();
    point.cohesive = p.neighbor;
    point.grain = p.grain;
    std::copy(p.normal.begin(), p.normal.end(), point.normal);
    for (auto m : p.masters)
    {
      const auto [it, inserted] = compact.emplace(m, compact.size());
      _batch.master.push_back(it->second);
      for (const auto d : make_range(_geometry.dimension))
      {
        const auto id = _master_dofs[m][d];
        if (inserted)
          _indices.push_back(id);
        ids.push_back(id);
      }
    }
    for (auto q : index_range(points))
    {
      point.first_shape = _batch.basis.size();
      point.weight = points[q].weight;
      if (!point.cohesive)
        point.material_point = _batch.bulk_points++;
      _batch.points.push_back(point);
      for (auto m : index_range(p.masters))
      {
        const auto & s = shapes[q * point.width + m];
        const auto & mean = avg && !point.cohesive ? means[m] : s.grad;
        _batch.basis.push_back(
            {s.value, {s.grad[0], s.grad[1], s.grad[2]}, {mean[0], mean[1], mean[2]}});
      }
    }
    _batch.rows += ids.size();
    _batch.entries += ids.size() * ids.size();
  }
  if (getParam<bool>("use_kokkos"))
  {
#ifdef MOOSE_KOKKOS_ENABLED
    _device = SCZM::makePhysicalDeviceBatch(_batch, _indices.size());
    if (isParamValid("crystal_model"))
      _memory_device = _device->memoryDevice();
#else
    paramError("use_kokkos", "This build has no Kokkos backend.");
#endif
  }
  if (isParamValid("crystal_model"))
  {
    if (!_law.finite || !_fe_problem.isTransient())
      paramError("crystal_model",
                 "Use finite strain and a transient executioner for crystal history.");
    const auto & angles = getParam<std::vector<RealVectorValue>>("grain_orientations");
    std::vector<Real> orientation;
    for (const auto & point : _batch.points)
      if (!point.cohesive)
      {
        if (!angles.empty() && point.grain > angles.size())
          paramError("grain_orientations", "Missing a grain orientation.");
        for (auto d : make_range(3u))
          orientation.push_back(angles.empty() ? 0. : angles[point.grain - 1](d));
      }
    _crystal = SCZM::makePhysicalCrystalPlasticity(
        getParam<FileName>("crystal_model"),
        getParam<bool>("crystal_eager"),
        isParamValid("crystal_device") ? getParam<std::string>("crystal_device") : _memory_device,
        orientation);
    if (_history.empty())
    {
      _history.resize(10 * _batch.bulk_points);
      for (auto q : make_range(_batch.bulk_points))
        for (auto d : make_range(3u))
          _history[10 * q + 4 * d] = 1;
      _older_history = _history;
    }
    if (_history.size() != 10 * _batch.bulk_points || _older_history.size() != _history.size())
      mooseError("Physical crystal history requires the same reference partition on restart.");
  }
  if (_device)
  {
    decltype(_batch.points){}.swap(_batch.points);
    decltype(_batch.basis){}.swap(_batch.basis);
    decltype(_batch.master){}.swap(_batch.master);
  }
}

bool
SCZMPhysicalAssembly::evaluateHost(const std::vector<Real> & u,
                                   bool r,
                                   bool k,
                                   std::vector<Real> & residual,
                                   std::vector<Real> & matrix) const
{
  for (const auto & pt : _batch.points)
  {
    SCZM::PhysicalPointState s{};
    s.mu = _law.mu;
    s.lambda = _law.lambda;
    s.normal_stiffness = _law.kn;
    s.tangent_stiffness = _law.kt;
    s.finite = _law.finite;
    s.cohesive = pt.cohesive;
    std::copy_n(pt.normal, 3, s.n);
    const auto * basis = &_batch.basis[pt.first_shape];
    s.gather(u.data(), _batch.master.data() + pt.first_master, basis, pt.width, pt.components);
    if (!s.initialize())
      return false;
    if (_crystal && !pt.cohesive)
      s.setResponse(_response, pt.material_point);
    if (s.cohesive && s.finite && _law.kn != _law.kt)
    {
      RankTwoTensor F, R;
      for (auto i : make_range(3u))
        for (auto j : make_range(3u))
          F(i, j) = s.f[i][j];
      F.getRUDecompositionRotation(R);
      auto dR = CohesiveZoneModelTools::computedRdF(R, R.transpose() * F);
      for (auto i : make_range(3u))
      {
        s.axis[i] = 0;
        for (auto j : make_range(3u))
        {
          s.axis[i] += R(i, j) * s.n[j];
          for (auto a : make_range(3u))
            for (auto b : make_range(3u))
              s.daxis[i][a][b] += dR(i, j, a, b) * s.n[j];
        }
      }
    }
    const auto nd = pt.components * pt.width;
    for (auto i : make_range(nd))
    {
      if (r)
        residual[pt.first_row + i] +=
            pt.weight * s.residual(i % pt.components, basis[i / pt.components]);
      if (k)
        for (auto j : make_range(nd))
          matrix[pt.first_matrix + i * nd + j] += pt.weight * s.tangent(i % pt.components,
                                                                        basis[i / pt.components],
                                                                        j % pt.components,
                                                                        basis[j / pt.components]);
    }
  }
  return true;
}

void
SCZMPhysicalAssembly::execute()
{
  const bool both = _fe_problem.currentlyComputingResidualAndJacobian();
  const bool r = both || !_jacobian, k = both || _jacobian;
  std::vector<Real> u, residual(r ? _batch.rows : 0), matrix(k ? _batch.entries : 0);
  {
    TIME_SECTION("gatherMasterValues", 3);
    _system.currentSolution()->localize(u, _indices);
  }
  if (_crystal && !evaluateCrystal(u, _t, k, nullptr))
    return;
  bool valid;
  {
    TIME_SECTION("integratePhysicalWork", 3);
    valid = _device ? _device->evaluate(u, _law, _response, r, k, residual, matrix)
                    : evaluateHost(u, r, k, residual, matrix);
  }
  comm().min(valid);
  if (!valid)
  {
    rejectTrial("Nonpositive deformation determinant at a physical SCZM quadrature point.");
    return;
  }
  TIME_SECTION("insertMasterContributions", 3);
  auto & assembly = _fe_problem.assembly(0, _system.number());
  std::size_t row = 0, entry = 0;
  for (const auto & ids : _patch_dofs)
  {
    if (r)
    {
      std::vector<Real> vals(residual.begin() + row, residual.begin() + row + ids.size());
      for (auto i : index_range(ids))
        vals[i] *= _system.getVariable(0, _variable[i % _geometry.dimension]).scalingFactor();
      addResiduals(assembly, vals, ids, 1.);
    }
    if (k)
    {
      DenseMatrix<Real> block(ids.size(), ids.size());
      for (auto i : index_range(ids))
      {
        auto scale = _system.getVariable(0, _variable[i % _geometry.dimension]).scalingFactor();
        for (auto j : index_range(ids))
          block(i, j) = scale * matrix[entry + i * ids.size() + j];
      }
      addJacobian(assembly, block, ids, ids, 1.);
    }
    row += ids.size();
    entry += ids.size() * ids.size();
  }
  if (r)
    _fe_problem.addCachedResidual(0);
  if (k)
    _fe_problem.addCachedJacobian(0);
}

Real *
SCZMPhysicalAssembly::constitutiveInput(const std::vector<Real> & u)
{
  TIME_SECTION("physicalConstitutiveInput", 3);
  Real * input = nullptr;
  bool valid = true;
  if (_device)
    valid = _device->project(u, input, _batch.bulk_points);
  else
  {
    _phi.resize(9 * _batch.bulk_points);
    input = _phi.data();
    for (const auto & pt : _batch.points)
      if (!pt.cohesive)
      {
        SCZM::PhysicalPointState state{};
        state.finite = true;
        state.gather(u.data(),
                     _batch.master.data() + pt.first_master,
                     _batch.basis.data() + pt.first_shape,
                     pt.width,
                     pt.components);
        if (!state.initialize())
        {
          valid = false;
          break;
        }
        for (auto i : make_range(3u))
          for (auto d : make_range(3u))
            input[9 * pt.material_point + 3 * i + d] = state.alpha * state.f[i][d];
      }
  }
  comm().min(valid);
  if (!valid)
    mooseException("Invalid physical deformation in the crystal batch.");
  return input;
}

void
SCZMPhysicalAssembly::timestepSetup()
{
  // solutionOld is the last accepted displacement. Advance once per accepted time,
  // so retries and all Newton evaluations use identical committed constitutive history.
  if (!_crystal || _history_time >= _t_old)
    return;
  std::vector<Real> u, next;
  _system.solutionOld().localize(u, _indices);
  evaluateCrystal(u, _t_old, false, &next);
  _older_history.swap(_history);
  _history.swap(next);
  _older_time = _history_time;
  _history_time = _t_old;
}

void
SCZMPhysicalAssembly::rejectTrial(const std::string & reason)
{
  _console << reason << std::endl;
  // PRE_KERNELS returns before element assembly. An empty residual from a rejected
  // evaluation must never look like equilibrium to the nonlinear solver.
  if (_fe_problem.computingNonlinearResid() && !_fe_problem.computingScalingResidual())
    LibmeshPetscCall(SNESSetFunctionDomainError(_system.getSNES()));
  else
    _fe_problem.setFailNextNonlinearConvergenceCheck();
}

bool
SCZMPhysicalAssembly::evaluateCrystal(const std::vector<Real> & u,
                                      Real time,
                                      bool jacobian,
                                      std::vector<Real> * accepted)
{
  std::string error;
  try
  {
    auto input = constitutiveInput(u);
    TIME_SECTION("evaluateCrystalModel", 3);
    _crystal->evaluate(input,
                       _memory_device,
                       _history,
                       _older_history,
                       time,
                       _history_time,
                       _older_time,
                       jacobian,
                       accepted ? nullptr : &_response,
                       accepted);
  }
  catch (const MooseException & e)
  {
    error = e.what();
  }
  catch (const std::exception & e)
  {
    mooseError("Physical crystal model evaluation failed: ", e.what());
  }
  bool failed = !error.empty();
  processor_id_type pid;
  comm().maxloc(failed, pid);
  if (!failed)
    return true;
  comm().broadcast(error, pid);
  if (accepted)
    mooseError("Cannot reconstruct an accepted physical crystal state: ", error);
  rejectTrial(error);
  return false;
}
