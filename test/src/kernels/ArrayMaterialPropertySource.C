//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ArrayMaterialPropertySource.h"
#include "VariableSizeMaterialPropertiesInterface.h"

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
      "ds/du with respect to this variable, a RealEigenVector (component-wise), a "
      "BlockDiagonalMatrix (coupled within each site) or a RealEigenMatrix (all coupled)");
  params.addCoupledVar("v", "Coupled standard variables the source depends on");
  params.addParam<std::vector<MaterialPropertyName>>(
      "source_coupled_derivatives", {}, "ds/dv (RealEigenVector) for each variable in 'v'");
  params.addCoupledVar("w", "Coupled array variables the source depends on");
  params.addParam<std::vector<MaterialPropertyName>>(
      "source_array_derivatives",
      {},
      "ds/dw (BlockDiagonalMatrix or RealEigenMatrix) for each variable in 'w'");
  return params;
}

ArrayMaterialPropertySource::ArrayMaterialPropertySource(const InputParameters & parameters)
  : ArrayKernel(parameters),
    _source(getMaterialProperty<RealEigenVector>("source")),
    _dsource_du(getDerivative(getParam<MaterialPropertyName>("source_derivative")))
{
  const auto & names = getParam<std::vector<MaterialPropertyName>>("source_coupled_derivatives");
  if (names.size() != coupledComponents("v"))
    paramError("source_coupled_derivatives", "Provide one derivative for each variable in 'v'.");
  for (const auto i : index_range(names))
  {
    _v_vars.push_back(coupled("v", i));
    _dsource_dv.push_back(&getMaterialPropertyByName<RealEigenVector>(names[i]));
  }

  const auto & array_names =
      getParam<std::vector<MaterialPropertyName>>("source_array_derivatives");
  if (array_names.size() != coupledComponents("w"))
    paramError("source_array_derivatives", "Provide one derivative for each variable in 'w'.");
  for (const auto i : index_range(array_names))
  {
    _w_vars.push_back(coupled("w", i));
    _dsource_dw.push_back(getDerivative(array_names[i]));
  }
}

void
ArrayMaterialPropertySource::initialSetup()
{
  const auto blocks = blockRestricted() ? blockIDs() : meshBlockIDs();
  const auto & warehouse = _fe_problem.getMaterialWarehouse();
  Moose::checkArrayMaterialPropertySize(*this, warehouse, blocks, "source", _count, false);
  Moose::checkArrayMaterialPropertySize(
      *this, warehouse, blocks, "source_derivative", _count, !_dsource_du.vector);
}

void
ArrayMaterialPropertySource::checkSize(const RealEigenVector & v, const std::string & what) const
{
  // The setup check does not see materials without a size interface, nor the coupled derivatives
  if (static_cast<unsigned int>(v.size()) != _count)
    mooseError(
        "The ", what, " has ", v.size(), " values; it needs one per component (", _count, ").");
}

ArrayMaterialPropertySource::Derivative
ArrayMaterialPropertySource::getDerivative(const MaterialPropertyName & name)
{
  Derivative d;
  if (hasMaterialPropertyByName<RealEigenVector>(name))
    d.vector = &getMaterialPropertyByName<RealEigenVector>(name);
  else if (hasMaterialPropertyByName<BlockDiagonalMatrix>(name))
    d.blocks = &getMaterialPropertyByName<BlockDiagonalMatrix>(name);
  else
    d.matrix = &getMaterialPropertyByName<RealEigenMatrix>(name);
  return d;
}

RealEigenMatrix
ArrayMaterialPropertySource::dense(const Derivative & d, const unsigned int cols) const
{
  const RealEigenMatrix m = d.vector   ? RealEigenMatrix((*d.vector)[_qp].asDiagonal())
                            : d.blocks ? (*d.blocks)[_qp].dense()
                                       : (*d.matrix)[_qp];
  if (m.rows() != _count || m.cols() != cols)
    mooseError("A derivative of the source is ",
               m.rows(),
               " x ",
               m.cols(),
               "; with these variables it must be ",
               _count,
               " x ",
               cols,
               ".");
  return m;
}

void
ArrayMaterialPropertySource::computeQpResidual(RealEigenVector & residual)
{
  if (_i == 0)
    checkSize(_source[_qp], "source");
  residual = -_source[_qp] * _test[_i][_qp];
}

RealEigenVector
ArrayMaterialPropertySource::computeQpJacobian()
{
  const RealEigenVector d = _dsource_du.vector
                                ? (*_dsource_du.vector)[_qp]
                                : RealEigenVector(dense(_dsource_du, _count).diagonal());
  checkSize(d, "source derivative");
  return -d * _phi[_j][_qp] * _test[_i][_qp];
}

RealEigenMatrix
ArrayMaterialPropertySource::computeQpOffDiagJacobian(const MooseVariableFEBase & jvar)
{
  if (jvar.number() == _var.number())
    return -dense(_dsource_du, _count) * _phi[_j][_qp] * _test[_i][_qp];
  for (const auto i : index_range(_v_vars))
    if (jvar.number() == _v_vars[i])
    {
      checkSize((*_dsource_dv[i])[_qp], "derivative of the source with respect to '" + jvar.name() + "'");
      return -(*_dsource_dv[i])[_qp] * _phi[_j][_qp] * _test[_i][_qp];
    }
  for (const auto i : index_range(_w_vars))
    if (jvar.number() == _w_vars[i])
      return -dense(_dsource_dw[i], jvar.count()) * _phi[_j][_qp] * _test[_i][_qp];
  return RealEigenMatrix::Zero(_count, jvar.count());
}
