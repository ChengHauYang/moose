//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosSCZMInterfaceTractionSampler.h"

#include <algorithm>
#include <tuple>

registerKokkosInterfaceUserObject("ShiftedBoundaryMethodTestApp",
                                  KokkosSCZMInterfaceTractionSampler);

InputParameters
KokkosSCZMInterfaceTractionSampler::validParams()
{
  auto params = InterfaceUserObject::validParams();
  params += Moose::Kokkos::VectorPostprocessor::validParams();
  params.addClassDescription("Test-only sampler of an interface traction property at every "
                             "interface quadrature point.");
  params.addParam<MaterialPropertyName>(
      "traction", "PK1traction", "The interface traction property to sample.");
  params.set<ExecFlagEnum>("execute_on") = EXEC_TIMESTEP_END;
  return params;
}

KokkosSCZMInterfaceTractionSampler::KokkosSCZMInterfaceTractionSampler(
    const InputParameters & parameters)
  : InterfaceUserObject(parameters),
    Moose::Kokkos::VectorPostprocessor(this),
    _dim(_fe_problem.mesh().dimension()),
    _traction_property(getKokkosMaterialProperty<Real, 1>("traction")),
    _x(declareVector("x")),
    _y(declareVector("y")),
    _z(declareVector("z"))
{
  if (n_processors() > 1)
    mooseError("KokkosSCZMInterfaceTractionSampler samples only the faces of one process.");

  const std::vector<std::string> components{"x", "y", "z"};
  for (const auto i : make_range(_dim))
    _traction.push_back(&declareVector("traction_" + components[i]));
}

void
KokkosSCZMInterfaceTractionSampler::initialize()
{
  // The interface faces are known only after the Kokkos mesh is initialized
  if (!_qp_points.isAlloc())
  {
    std::size_t n_qps = 0;
    for (const auto & face : kokkosInterfaceFaces())
      n_qps = std::max<std::size_t>(n_qps, face.qp_map_offset + face.n_qps);
    _qp_points.create(n_qps);
    _qp_tractions.create(n_qps);
  }
  _qp_tractions = Moose::Kokkos::Real3{};
}

void
KokkosSCZMInterfaceTractionSampler::finalize()
{
  _qp_points.copyToHost();
  _qp_tractions.copyToHost();

  for (auto * vector : {&_x, &_y, &_z})
    vector->clear();
  for (auto * vector : _traction)
    vector->clear();

  // The face cache order follows an unordered set of boundary elements, whose iteration order
  // differs between standard libraries, so the rows follow the primary element ID and side instead
  std::vector<const Moose::Kokkos::InterfaceFaceRecord *> ordered_faces;
  for (const auto & face : kokkosInterfaceFaces())
    ordered_faces.push_back(&face);
  std::sort(ordered_faces.begin(),
            ordered_faces.end(),
            [](const auto * const a, const auto * const b)
            { return std::tie(a->elem_id, a->side) < std::tie(b->elem_id, b->side); });

  for (const auto * const face : ordered_faces)
    for (const auto qp : make_range(face->n_qps))
    {
      const auto index = face->qp_map_offset + qp;
      _x.push_back(_qp_points[index](0));
      _y.push_back(_qp_points[index](1));
      _z.push_back(_qp_points[index](2));
      for (const auto i : make_range(_dim))
        _traction[i]->push_back(_qp_tractions[index](i));
    }
}
