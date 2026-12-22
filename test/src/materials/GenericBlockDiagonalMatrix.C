//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "GenericBlockDiagonalMatrix.h"

registerMooseObject("MooseTestApp", GenericBlockDiagonalMatrix);

InputParameters
GenericBlockDiagonalMatrix::validParams()
{
  InputParameters params = Material::validParams();
  params.addClassDescription("Declares a BlockDiagonalMatrix material property with equal blocks.");
  params.addRequiredParam<MaterialPropertyName>("prop_name", "The name of the property");
  params.addRequiredParam<unsigned int>("n_blocks", "The number of blocks");
  params.addRequiredParam<unsigned int>("block_rows", "The number of rows of a block");
  params.addRequiredParam<unsigned int>("block_cols", "The number of columns of a block");
  params.addRequiredParam<std::vector<Real>>("values", "The values of a block, row by row");
  return params;
}

GenericBlockDiagonalMatrix::GenericBlockDiagonalMatrix(const InputParameters & parameters)
  : Material(parameters),
    _prop(declareProperty<BlockDiagonalMatrix>(getParam<MaterialPropertyName>("prop_name"))),
    _n_blocks(getParam<unsigned int>("n_blocks")),
    _block_rows(getParam<unsigned int>("block_rows")),
    _block_cols(getParam<unsigned int>("block_cols")),
    _values(getParam<std::vector<Real>>("values"))
{
  if (_values.size() != _block_rows * _block_cols)
    paramError("values", "Needs block_rows x block_cols values.");
}

void
GenericBlockDiagonalMatrix::computeQpProperties()
{
  _prop[_qp].setZero(_n_blocks, _block_rows, _block_cols);
  for (const auto b : make_range(_n_blocks))
    std::copy(_values.begin(), _values.end(), _prop[_qp].data() + b * _values.size());
}
