//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCZMHex8Assembly.h"
#include "NonlinearSystemBase.h"
#include "MooseVariableFieldBase.h"
#include "CohesiveZoneModelTools.h"
#include "libmesh/elem.h"
#include "libmesh/mesh_base.h"
#include <fstream>

registerMooseObject("ShiftedBoundaryMethodApp", SCZMHex8Assembly);

namespace
{
SCZM::Hex8Quadrature
readGeometry(const FileName & path)
{
  std::ifstream in(path);
  if (!in)
    mooseError("Cannot open physical HEX8 geometry ", path);
  return SCZM::Hex8Quadrature(in);
}
}

InputParameters
SCZMHex8Assembly::validParams()
{
  auto p = GeneralUserObject::validParams();
  p += TaggingInterface::validParams();
  p.addClassDescription(
      "Integrates physical bulk and cohesive virtual work directly on Cartesian HEX8 masters.");
  p.addRequiredParam<FileName>(
      "geometry", "Precomputed physical quadrature and grainwise Cartesian extension.");
  p.addRequiredParam<std::vector<NonlinearVariableName>>(
      "displacements", "Three Cartesian displacement components.");
  p.addRequiredRangeCheckedParam<Real>("young_modulus", "young_modulus>0", "Young's modulus.");
  p.addRequiredRangeCheckedParam<Real>(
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
  p.addParam<std::string>(
      "crystal_device", "cpu", "Torch device for the crystal constitutive batch.");
  p.addParam<std::vector<RealVectorValue>>("grain_orientations",
                                           {},
                                           "Modified Rodrigues orientations ordered by grain ID "
                                           "starting at one. The default is identity.");
  auto & flag = p.set<ExecFlagEnum>("execute_on", true);
  flag.addAvailableFlags(EXEC_PRE_KERNELS);
  flag = EXEC_PRE_KERNELS;
  return p;
}

SCZMHex8Assembly::SCZMHex8Assembly(const InputParameters & p)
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
  if (vars.size() != 3)
    paramError("displacements", "Expected three Cartesian components.");
  for (auto i : make_range(3u))
    _variable[i] = _system.getVariable(0, vars[i]).number();
  const auto e = getParam<Real>("young_modulus"), nu = getParam<Real>("poissons_ratio");
  _law = {getParam<bool>("finite_strain"),
          e / (2 * (1 + nu)),
          e * nu / ((1 + nu) * (1 - 2 * nu)),
          getParam<Real>("normal_stiffness"),
          getParam<Real>("tangential_stiffness")};
  _system.addExtraSparsityCallback([this](auto & graph, auto & diag, auto & off)
                                   { augment(graph, diag, off); });
}

void
SCZMHex8Assembly::locateMasters()
{
  if (!_nodes.empty())
    return;
  auto & mesh = _fe_problem.mesh().getMesh();
  if (!mesh.is_serial())
    mooseError("Physical HEX8 ownership currently requires a replicated master mesh.");
  using Key = std::pair<subdomain_id_type, std::array<unsigned, 3>>;
  std::map<Key, const Node *> nodes;
  for (const auto * el : mesh.active_element_ptr_range())
  {
    if (el->type() != libMesh::HEX8)
      mooseError("Expected a Cartesian HEX8 master mesh.");
    for (auto i : make_range(8u))
    {
      const auto * node = el->node_ptr(i);
      std::array<unsigned, 3> ij;
      for (auto d : make_range(3u))
      {
        const auto x = (*node)(d)*_geometry.n;
        ij[d] = std::lround(x);
        if (std::abs(x - ij[d]) > libMesh::TOLERANCE)
          mooseError("Master node outside Cartesian lattice.");
      }
      const auto [it, inserted] = nodes.emplace(Key{el->subdomain_id(), ij}, node);
      if (!inserted && it->second != node)
        mooseError("Duplicate master in one grain.");
    }
  }
  if (nodes.size() != _geometry.masters.size())
    mooseError("HEX8 master mesh and quadrature differ.");
  std::set<dof_id_type> unique;
  for (const auto & m : _geometry.masters)
  {
    const auto pos = nodes.find({m.grain, m.vertex});
    if (pos == nodes.end())
      mooseError("Missing Cartesian master for grain ", m.grain);
    const auto * node = pos->second;
    if (!unique.insert(node->id()).second)
      mooseError("Physical grains must have independent traces.");
    _nodes.push_back(node);
  }
}

void
SCZMHex8Assembly::augment(libMesh::SparsityPattern::Graph & graph,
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
      for (auto var : _variable)
        ids.push_back(_nodes[m]->dof_number(_system.number(), var, 0));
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
SCZMHex8Assembly::initialSetup()
{
  locateMasters();
  const auto avg = getParam<bool>("volumetric_locking_correction");
  std::map<unsigned, unsigned> compact;
  for (const auto & p : _geometry.patches)
  {
    // Each physical patch is integrated exactly once, including when its masters span ranks.
    if (_nodes[p.masters.front()]->processor_id() != processor_id())
      continue;
    auto & ids = _patch_dofs.emplace_back();
    SCZM::HexWorkPoint point{};
    point.first_master = _batch.master.size();
    point.first_row = _batch.rows;
    point.first_matrix = _batch.entries;
    point.width = p.masters.size();
    point.cohesive = p.neighbor;
    point.grain = p.grain;
    std::copy(p.normal.begin(), p.normal.end(), point.normal);
    for (auto m : p.masters)
    {
      const auto [it, inserted] = compact.emplace(m, compact.size());
      _batch.master.push_back(it->second);
      for (auto var : _variable)
      {
        const auto id = _nodes[m]->dof_number(_system.number(), var, 0);
        if (inserted)
          _indices.push_back(id);
        ids.push_back(id);
      }
    }
    for (auto q : index_range(p.points))
    {
      point.first_shape = _batch.basis.size();
      point.weight = p.points[q].weight;
      if (!point.cohesive)
        point.material_point = _batch.bulk_points++;
      _batch.points.push_back(point);
      for (auto m : index_range(p.masters))
      {
        const auto & s = p.shapes[q * point.width + m];
        const auto & mean = avg && !point.cohesive ? p.mean_gradient[m] : s.grad;
        _batch.basis.push_back(
            {s.value, {s.grad[0], s.grad[1], s.grad[2]}, {mean[0], mean[1], mean[2]}});
      }
    }
    _batch.rows += ids.size();
    _batch.entries += ids.size() * ids.size();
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
    _crystal = SCZM::makeHexCrystalPlasticity(getParam<FileName>("crystal_model"),
                                              getParam<bool>("crystal_eager"),
                                              getParam<std::string>("crystal_device"),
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
  if (getParam<bool>("use_kokkos"))
  {
#ifdef MOOSE_KOKKOS_ENABLED
    _device = SCZM::makeHexDeviceBatch(_batch, _indices.size());
#else
    paramError("use_kokkos", "This build has no Kokkos backend.");
#endif
  }
}

bool
SCZMHex8Assembly::evaluateHost(const std::vector<Real> & u,
                               bool r,
                               bool k,
                               std::vector<Real> & residual,
                               std::vector<Real> & matrix) const
{
  for (const auto & pt : _batch.points)
  {
    SCZM::HexPointState s{};
    s.mu = _law.mu;
    s.lambda = _law.lambda;
    s.normal_stiffness = _law.kn;
    s.tangent_stiffness = _law.kt;
    s.finite = _law.finite;
    s.cohesive = pt.cohesive;
    std::copy_n(pt.normal, 3, s.n);
    const auto * basis = &_batch.basis[pt.first_shape];
    for (auto m : make_range(pt.width))
      for (auto i : make_range(3u))
      {
        const auto value = u[3 * _batch.master[pt.first_master + m] + i];
        s.gap[i] += value * basis[m].value;
        for (auto d : make_range(3u))
        {
          s.f[i][d] += value * basis[m].g[d];
          s.m[i][d] += value * basis[m].mean[d];
        }
      }
    if (!s.initialize())
      return false;
    if (_crystal && !pt.cohesive)
      s.setResponse(&_response[pt.material_point], k);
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
    const auto nd = 3 * pt.width;
    for (auto i : make_range(nd))
    {
      if (r)
        residual[pt.first_row + i] += pt.weight * s.residual(i % 3, basis[i / 3]);
      if (k)
        for (auto j : make_range(nd))
          matrix[pt.first_matrix + i * nd + j] +=
              pt.weight * s.tangent(i % 3, basis[i / 3], j % 3, basis[j / 3]);
    }
  }
  return true;
}

void
SCZMHex8Assembly::execute()
{
  const bool both = _fe_problem.currentlyComputingResidualAndJacobian();
  const bool r = both || !_jacobian, k = both || _jacobian;
  std::vector<Real> u, residual(r ? _batch.rows : 0), matrix(k ? _batch.entries : 0);
  _system.currentSolution()->localize(u, _indices);
  if (_crystal)
    _crystal->evaluate(constitutiveInput(u),
                       _history,
                       _older_history,
                       _t,
                       _history_time,
                       _older_time,
                       k,
                       &_response,
                       nullptr);
  bool valid = _device ? _device->evaluate(u, _law, _response, r, k, residual, matrix)
                       : evaluateHost(u, r, k, residual, matrix);
  comm().min(valid);
  if (!valid)
    mooseException("Nonpositive deformation determinant at a physical HEX8 quadrature point.");
  auto & assembly = _fe_problem.assembly(0, _system.number());
  std::size_t row = 0, entry = 0;
  for (const auto & ids : _patch_dofs)
  {
    if (r)
    {
      std::vector<Real> vals(residual.begin() + row, residual.begin() + row + ids.size());
      for (auto i : index_range(ids))
        vals[i] *= _system.getVariable(0, _variable[i % 3]).scalingFactor();
      addResiduals(assembly, vals, ids, 1.);
    }
    if (k)
    {
      DenseMatrix<Real> block(ids.size(), ids.size());
      for (auto i : index_range(ids))
      {
        auto scale = _system.getVariable(0, _variable[i % 3]).scalingFactor();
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

std::vector<Real>
SCZMHex8Assembly::constitutiveInput(const std::vector<Real> & u)
{
  std::vector<Real> phi(9 * _batch.bulk_points);
  bool valid = true;
  for (const auto & pt : _batch.points)
    if (!pt.cohesive)
    {
      SCZM::HexPointState state{};
      state.finite = true;
      for (auto a : make_range(pt.width))
      {
        const auto & b = _batch.basis[pt.first_shape + a];
        for (auto i : make_range(3u))
        {
          const Real v = u[3 * _batch.master[pt.first_master + a] + i];
          for (auto d : make_range(3u))
          {
            state.f[i][d] += v * b.g[d];
            state.m[i][d] += v * b.mean[d];
          }
        }
      }
      if (!state.initialize())
      {
        valid = false;
        break;
      }
      for (auto i : make_range(3u))
        for (auto d : make_range(3u))
          phi[9 * pt.material_point + 3 * i + d] = state.alpha * state.f[i][d];
    }
  comm().min(valid);
  if (!valid)
    mooseException("Invalid physical deformation in the crystal batch.");
  return phi;
}

void
SCZMHex8Assembly::timestepSetup()
{
  // solutionOld is the last accepted displacement. Advance once per accepted time,
  // so retries and all Newton evaluations use identical committed constitutive history.
  if (!_crystal || _history_time >= _t_old)
    return;
  std::vector<Real> u, next;
  _system.solutionOld().localize(u, _indices);
  _crystal->evaluate(constitutiveInput(u),
                     _history,
                     _older_history,
                     _t_old,
                     _history_time,
                     _older_time,
                     false,
                     nullptr,
                     &next);
  _older_history.swap(_history);
  _history.swap(next);
  _older_time = _history_time;
  _history_time = _t_old;
}
