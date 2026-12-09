//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCZMPhysicalElasticity.h"
#include "MooseMesh.h"
#include "libmesh/elem.h"

registerMooseObject("ShiftedBoundaryMethodApp", SCZMPhysicalElasticity);

void
SCZM::addElasticityParams(InputParameters & params)
{
  params.addRequiredCoupledVar("displacements", "Two plane-strain displacement components.");
  params.addRequiredRangeCheckedParam<unsigned int>(
      "component", "component < 2", "Displacement equation component.");
  params.addRequiredRangeCheckedParam<Real>(
      "shear_modulus", "shear_modulus > 0", "Grain shear modulus.");
  params.addRequiredRangeCheckedParam<Real>(
      "bulk_modulus", "bulk_modulus > 0", "Three-dimensional grain bulk modulus.");
  params.addParam<bool>("large_kinematics", false, "Use compressible neo-Hookean elasticity.");
  params.addParam<bool>("volumetric_locking_correction",
                        false,
                        "Project the dilatation over the physical grain-cell intersection.");
  params.addClassDescription("Plane-strain elastic virtual work on aggregated Cartesian Q1 fields "
                             "with physical integration.");
}

InputParameters
SCZMPhysicalElasticity::validParams()
{
  auto params = Kernel::validParams();
  SCZM::addElasticityParams(params);
  return params;
}

SCZMPhysicalElasticity::SCZMPhysicalElasticity(const InputParameters & params)
  : Kernel(params),
    _component(getParam<unsigned int>("component")),
    _mean_index(_mesh.getMesh().get_elem_integer_index("sczm_mean_grad")),
    _finite(getParam<bool>("large_kinematics")),
    _project(getParam<bool>("volumetric_locking_correction")),
    _mu(getParam<Real>("shear_modulus")),
    _lambda(getParam<Real>("bulk_modulus") - 2 * _mu / 3)
{
  if (coupledComponents("displacements") != 2 ||
      coupled("displacements", _component) != _var.number())
    paramError("displacements",
               "Supply both components in x,y order and select the matching kernel variable.");
  for (const auto d : make_range(2u))
  {
    if (const auto & fe = getVar("displacements", d)->feType();
        fe.order != libMesh::SECOND || fe.family != libMesh::LAGRANGE)
      paramError("displacements", "The integration mesh requires second-order Lagrange variables.");
    _vars[d] = coupled("displacements", d);
    _grad[d] = &coupledGradient("displacements", d);
    _values[d] = &coupledDofValues("displacements", d);
  }
}

SCZM::ShapeGradient
SCZMPhysicalElasticity::shapeGradient(unsigned int i, const RealGradient & local) const
{
  SCZM::Gradient g = {{local(0), local(1)}};
  if (!_project)
    return {g, g};
  const auto mean = _current_elem->get_extra_datum<std::array<Real, 12>>(_mean_index);
  return {g, {{mean[2 * i], mean[2 * i + 1]}}};
}

SCZM::PlaneStrainElasticity
SCZMPhysicalElasticity::point() const
{
  SCZM::PlaneStrainElasticity state{};
  state.mu = _mu;
  state.lambda = _lambda;
  state.finite = _finite;
  const auto mean = _current_elem->get_extra_datum<std::array<Real, 12>>(_mean_index);
  for (const auto i : make_range(2u))
    for (const auto j : make_range(2u))
    {
      state.grad[i].x[j] = (*_grad[i])[_qp](j);
      if (_project)
        for (const auto a : make_range(6u))
          state.mean_grad[i].x[j] += mean[2 * a + j] * (*_values[i])[a];
      else
        state.mean_grad[i].x[j] = state.grad[i].x[j];
    }
  if (!state.init())
    throw MooseException(
        "Nonpositive local or mean deformation determinant on a physical SCZM grain.");
  return state;
}

Real
SCZMPhysicalElasticity::computeQpResidual()
{
  return point().residual(_component, shapeGradient(_i, _grad_test[_i][_qp]));
}

Real
SCZMPhysicalElasticity::tangent(unsigned int component) const
{
  return point().jacobian(_component,
                          shapeGradient(_i, _grad_test[_i][_qp]),
                          component,
                          shapeGradient(_j, _grad_phi[_j][_qp]));
}
Real
SCZMPhysicalElasticity::computeQpJacobian()
{
  return tangent(_component);
}
Real
SCZMPhysicalElasticity::computeQpOffDiagJacobian(unsigned int jvar)
{
  return jvar == _vars[1 - _component] ? tangent(1 - _component) : 0;
}
