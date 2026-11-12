//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ArrayMaterialPropertySource.h"

registerMooseObject("MooseTestApp", ArrayMaterialPropertySource);

InputParameters
ArrayMaterialPropertySource::validParams()
{
  InputParameters params = ArrayKernel::validParams();
  params.addClassDescription("Source term -s for an array variable, with s and its derivatives "
                             "given by material properties.");
  params.addRequiredParam<MaterialPropertyName>("source", "The source s (RealEigenVector)");
  params.addRequiredParam<MaterialPropertyName>(
      "source_derivative",
      "ds/du with respect to this variable, a RealEigenVector (component-wise) or a "
      "RealEigenMatrix (components coupled)");
  params.addCoupledVar("v", "Coupled standard variables the source depends on");
  params.addParam<std::vector<MaterialPropertyName>>(
      "source_coupled_derivatives", {}, "ds/dv (RealEigenVector) for each variable in 'v'");
  return params;
}

ArrayMaterialPropertySource::ArrayMaterialPropertySource(const InputParameters & parameters)
  : ArrayKernel(parameters),
    _source(getMaterialProperty<RealEigenVector>("source")),
    _dsource_du_vector(hasMaterialProperty<RealEigenVector>("source_derivative")
                           ? &getMaterialProperty<RealEigenVector>("source_derivative")
                           : nullptr),
    _dsource_du_matrix(
        _dsource_du_vector ? nullptr : &getMaterialProperty<RealEigenMatrix>("source_derivative"))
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
ArrayMaterialPropertySource::computeQpResidual(RealEigenVector & residual)
{
  residual = -_source[_qp] * _test[_i][_qp];
}

RealEigenVector
ArrayMaterialPropertySource::computeQpJacobian()
{
  const auto & d = _dsource_du_vector ? (*_dsource_du_vector)[_qp]
                                      : RealEigenVector((*_dsource_du_matrix)[_qp].diagonal());
  return -d * _phi[_j][_qp] * _test[_i][_qp];
}

RealEigenMatrix
ArrayMaterialPropertySource::computeQpOffDiagJacobian(const MooseVariableFEBase & jvar)
{
  if (jvar.number() == _var.number())
  {
    if (_dsource_du_vector)
      return computeQpJacobian().asDiagonal();
    const auto & m = (*_dsource_du_matrix)[_qp];
    if (m.rows() != _count || m.cols() != _count)
      mooseError("The derivative '",
                 getParam<MaterialPropertyName>("source_derivative"),
                 "' is ",
                 m.rows(),
                 " x ",
                 m.cols(),
                 "; a coupled-component derivative of this variable must be ",
                 _count,
                 " x ",
                 _count,
                 ".");
    return -m * _phi[_j][_qp] * _test[_i][_qp];
  }
  for (const auto i : index_range(_v_vars))
    if (jvar.number() == _v_vars[i])
      return -(*_dsource_dv[i])[_qp] * _phi[_j][_qp] * _test[_i][_qp];
  return RealEigenMatrix::Zero(_count, jvar.count());
}
