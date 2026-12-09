//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosSCZMPhysicalElasticity.h"

registerKokkosResidualObject("ShiftedBoundaryMethodApp", KokkosSCZMPhysicalElasticity);

InputParameters
KokkosSCZMPhysicalElasticity::validParams()
{
  auto params = Kernel::validParams();
  SCZM::addElasticityParams(params);
  return params;
}

KokkosSCZMPhysicalElasticity::KokkosSCZMPhysicalElasticity(const InputParameters & params)
  : Kernel(params),
    _component(getParam<unsigned int>("component")),
    _other_var(0),
    _mean_index(_mesh.getMesh().get_elem_integer_index("sczm_mean_grad")),
    _finite(getParam<bool>("large_kinematics")),
    _project(getParam<bool>("volumetric_locking_correction")),
    _mu(getParam<Real>("shear_modulus")),
    _lambda(getParam<Real>("bulk_modulus") - 2 * _mu / 3),
    _grad(kokkosCoupledGradients("displacements")),
    _values(kokkosCoupledDofValues("displacements"))
{
  if (coupledComponents("displacements") != 2 || _vars.size() != 1 ||
      coupled("displacements", _component) != _vars[0]->number())
    paramError("displacements",
               "Supply both components in x,y order and select the matching kernel variable.");
  _other_var = coupled("displacements", 1 - _component);
  for (const auto d : make_range(2u))
    if (const auto & fe = getVar("displacements", d)->feType();
        fe.order != libMesh::SECOND || fe.family != libMesh::LAGRANGE)
      paramError("displacements", "The integration mesh requires second-order Lagrange variables.");
}
