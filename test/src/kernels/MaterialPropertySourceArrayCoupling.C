//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "MaterialPropertySourceArrayCoupling.h"
#include "VariableSizeMaterialPropertiesInterface.h"

registerMooseObject("MooseTestApp", MaterialPropertySourceArrayCoupling);

InputParameters
MaterialPropertySourceArrayCoupling::validParams()
{
  InputParameters params = Kernel::validParams();
  params.addClassDescription(
      "Source term -s for a standard variable, with s depending on a coupled "
      "array variable, given with its derivatives by material properties.");
  params.addRequiredParam<MaterialPropertyName>("source", "The source s (Real)");
  params.addRequiredParam<MaterialPropertyName>("source_derivative",
                                                "ds/dv with respect to this variable (Real)");
  params.addRequiredCoupledVar("u", "The coupled array variable");
  params.addRequiredParam<MaterialPropertyName>("source_array_derivative",
                                                "ds/du (RealEigenVector)");
  return params;
}

MaterialPropertySourceArrayCoupling::MaterialPropertySourceArrayCoupling(
    const InputParameters & parameters)
  : Kernel(parameters),
    _source(getMaterialProperty<Real>("source")),
    _dsource_dv(getMaterialProperty<Real>("source_derivative")),
    _dsource_du(getMaterialProperty<RealEigenVector>("source_array_derivative")),
    _u_var(coupled("u")),
    _u_count(getArrayVar("u", 0)->count())
{
}

void
MaterialPropertySourceArrayCoupling::initialSetup()
{
  Moose::checkArrayMaterialPropertySize(*this,
                                        _fe_problem.getMaterialWarehouse(),
                                        blockRestricted() ? blockIDs() : meshBlockIDs(),
                                        "source_array_derivative",
                                        _u_count,
                                        /*is_matrix=*/false);
}

Real
MaterialPropertySourceArrayCoupling::computeQpResidual()
{
  return -_source[_qp] * _test[_i][_qp];
}

Real
MaterialPropertySourceArrayCoupling::computeQpJacobian()
{
  return -_dsource_dv[_qp] * _phi[_j][_qp] * _test[_i][_qp];
}

RealEigenVector
MaterialPropertySourceArrayCoupling::computeQpOffDiagJacobianArray(const ArrayMooseVariable & jvar)
{
  if (jvar.number() == _u_var)
  {
    if (_dsource_du[_qp].size() != _u_count)
      paramError("source_array_derivative",
                 "Has ",
                 _dsource_du[_qp].size(),
                 " values; it needs one per component of 'u' (",
                 _u_count,
                 ").");
    return -_dsource_du[_qp] * _phi[_j][_qp] * _test[_i][_qp];
  }
  return RealEigenVector::Zero(jvar.count());
}
