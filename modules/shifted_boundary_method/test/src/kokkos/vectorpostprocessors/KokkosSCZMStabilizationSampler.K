//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosSCZMStabilizationSampler.h"
#include "KokkosSCZMStabilizationData.h"

#include "libmesh/fe_base.h"
#include "libmesh/quadrature_gauss.h"

#include <algorithm>
#include <tuple>

registerMooseObject("ShiftedBoundaryMethodTestApp", KokkosSCZMStabilizationSampler);

InputParameters
KokkosSCZMStabilizationSampler::validParams()
{
  auto params = GeneralVectorPostprocessor::validParams();
  params.addClassDescription("Test-only sampler of the weighted traction stabilization data at "
                             "every interface quadrature point.");
  params.addRequiredParam<UserObjectName>("stabilization_data",
                                          "The KokkosSCZMStabilizationData to sample.");
  params.set<ExecFlagEnum>("execute_on") = EXEC_TIMESTEP_END;
  return params;
}

KokkosSCZMStabilizationSampler::KokkosSCZMStabilizationSampler(const InputParameters & parameters)
  : GeneralVectorPostprocessor(parameters),
    _data(getUserObject<KokkosSCZMStabilizationData>("stabilization_data")),
    _dim(_fe_problem.mesh().dimension()),
    _x(declareVector("x")),
    _y(declareVector("y")),
    _z(declareVector("z")),
    _beta(declareVector("beta")),
    _primary_weight(declareVector("primary_weight"))
{
  if (n_processors() > 1)
    mooseError("KokkosSCZMStabilizationSampler samples only the faces of one process.");

  const std::vector<std::string> components{"x", "y", "z"};
  for (const auto i : make_range(_dim))
  {
    _bulk_traction.push_back(&declareVector("bulk_traction_" + components[i]));
    _traction.push_back(&declareVector("traction_" + components[i]));
    _auxiliary_jump.push_back(&declareVector("auxiliary_jump_" + components[i]));
  }
}

void
KokkosSCZMStabilizationSampler::initialize()
{
  for (auto * vector : {&_x, &_y, &_z, &_beta, &_primary_weight})
    vector->clear();
  for (const auto i : make_range(_dim))
  {
    _bulk_traction[i]->clear();
    _traction[i]->clear();
    _auxiliary_jump[i]->clear();
  }
}

void
KokkosSCZMStabilizationSampler::execute()
{
  // The arrays are shallow copies sharing the data object's storage, so copying them to the host
  // updates its host copies; beta and the weights are already current on the host
  auto faces = _data.interfaceFaces();
  auto bulk_traction = _data.bulkTractions();
  auto traction = _data.stabilizedTractions();
  auto auxiliary_jump = _data.auxiliaryJumps();
  bulk_traction.copyToHost();
  traction.copyToHost();
  auxiliary_jump.copyToHost();
  const auto & beta = _data.stabilizationBetas();
  const auto & primary_weight = _data.primaryWeights();

  // The quadrature points of each primary face, recomputed on the host with the second-order Gauss
  // rule that the Kokkos assembly uses for first-order Lagrange displacements
  std::unique_ptr<libMesh::FEBase> fe(
      libMesh::FEBase::build(_dim, libMesh::FEType(FIRST, LAGRANGE)));
  libMesh::QGauss rule(_dim - 1, SECOND);
  fe->attach_quadrature_rule(&rule);
  const auto & xyz = fe->get_xyz();

  // The face cache order follows an unordered set of boundary elements, whose iteration order
  // differs between standard libraries, so the rows follow the primary element ID and side instead
  std::vector<const Moose::Kokkos::InterfaceFaceRecord *> ordered_faces;
  for (const auto & face : faces)
    ordered_faces.push_back(&face);
  std::sort(ordered_faces.begin(),
            ordered_faces.end(),
            [](const auto * const a, const auto * const b)
            { return std::tie(a->elem_id, a->side) < std::tie(b->elem_id, b->side); });

  for (const auto * const face_pointer : ordered_faces)
  {
    const auto & face = *face_pointer;
    fe->reinit(_fe_problem.mesh().elemPtr(face.elem_id), face.side);
    if (xyz.size() != face.n_qps)
      mooseError("The host face rule has ",
                 xyz.size(),
                 " points but the interface face has ",
                 face.n_qps,
                 ".");
    for (const auto qp : make_range(face.n_qps))
    {
      const auto index = face.qp_map_offset + qp;
      _x.push_back(xyz[qp](0));
      _y.push_back(xyz[qp](1));
      _z.push_back(xyz[qp](2));
      _beta.push_back(beta[index]);
      _primary_weight.push_back(primary_weight[index]);
      for (const auto i : make_range(_dim))
      {
        _bulk_traction[i]->push_back(bulk_traction[index](i));
        _traction[i]->push_back(traction[index](i));
        _auxiliary_jump[i]->push_back(auxiliary_jump[index](i));
      }
    }
  }
}
