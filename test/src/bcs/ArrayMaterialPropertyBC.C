//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ArrayMaterialPropertyBC.h"

registerMooseObject("MooseTestApp", ArrayMaterialPropertyBC);

InputParameters
ArrayMaterialPropertyBC::validParams()
{
  InputParameters params = ArrayIntegratedBC::validParams();
  params.addClassDescription("Boundary source -s for an array variable, with s and its derivatives "
                             "given by material properties.");
  params.addRequiredParam<MaterialPropertyName>("source", "The source s (RealEigenVector)");
  params.addRequiredParam<MaterialPropertyName>(
      "source_derivative", "ds/du with respect to this variable, component-wise (RealEigenVector)");
  params.addCoupledVar("v", "Coupled standard variables the source depends on");
  params.addParam<std::vector<MaterialPropertyName>>(
      "source_coupled_derivatives", {}, "ds/dv (RealEigenVector) for each variable in 'v'");
  return params;
}

ArrayMaterialPropertyBC::ArrayMaterialPropertyBC(const InputParameters & parameters)
  : ArrayIntegratedBC(parameters),
    _source(getMaterialProperty<RealEigenVector>("source")),
    _dsource_du(getMaterialProperty<RealEigenVector>("source_derivative"))
{
  const auto & names = getParam<std::vector<MaterialPropertyName>>("source_coupled_derivatives");
  if (names.size() != coupledComponents("v"))
    paramError("source_coupled_derivatives", "Provide one derivative for each variable in 'v'.");
  for (const auto i : index_range(names))
  {
    _v_vars.push_back(coupled("v", i));
    _dsource_dv.push_back(&getMaterialPropertyByName<RealEigenVector>(names[i]));
  }
}

void
ArrayMaterialPropertyBC::checkSize(const RealEigenVector & v, const std::string & what) const
{
  if (static_cast<unsigned int>(v.size()) != _count)
    mooseError(
        "The ", what, " has ", v.size(), " values; it needs one per component (", _count, ").");
}

void
ArrayMaterialPropertyBC::computeQpResidual(RealEigenVector & residual)
{
  if (_i == 0)
    checkSize(_source[_qp], "source");
  residual = -_source[_qp] * _test[_i][_qp];
}

RealEigenVector
ArrayMaterialPropertyBC::computeQpJacobian()
{
  checkSize(_dsource_du[_qp], "source derivative");
  return -_dsource_du[_qp] * _phi[_j][_qp] * _test[_i][_qp];
}

RealEigenMatrix
ArrayMaterialPropertyBC::computeQpOffDiagJacobian(const MooseVariableFEBase & jvar)
{
  for (const auto i : index_range(_v_vars))
    if (jvar.number() == _v_vars[i])
    {
      checkSize((*_dsource_dv[i])[_qp],
                "derivative of the source with respect to '" + jvar.name() + "'");
      return -(*_dsource_dv[i])[_qp] * _phi[_j][_qp] * _test[_i][_qp];
    }
  return ArrayIntegratedBC::computeQpOffDiagJacobian(jvar);
}
