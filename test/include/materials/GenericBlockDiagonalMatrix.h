//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Material.h"
#include "BlockDiagonalMatrix.h"

/**
 * Declares a BlockDiagonalMatrix material property with given blocks, all holding the same values.
 */
class GenericBlockDiagonalMatrix : public Material
{
public:
  static InputParameters validParams();

  GenericBlockDiagonalMatrix(const InputParameters & parameters);

protected:
  virtual void computeQpProperties() override;

  MaterialProperty<BlockDiagonalMatrix> & _prop;
  const unsigned int _n_blocks;
  const unsigned int _block_rows;
  const unsigned int _block_cols;
  const std::vector<Real> & _values;
};
