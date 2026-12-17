//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "BlockDiagonalMatrix.h"
#include "MooseError.h"

void
BlockDiagonalMatrix::setZero(const std::size_t n_blocks,
                             const std::size_t block_rows,
                             const std::size_t block_cols)
{
  _n_blocks = n_blocks;
  _block_rows = block_rows;
  _block_cols = block_cols;
  _values.assign(n_blocks * block_rows * block_cols, 0);
}

Eigen::Map<const BlockDiagonalMatrix::RowMajorMatrix>
BlockDiagonalMatrix::block(const std::size_t i) const
{
  mooseAssert(i < _n_blocks, "Block index out of range");
  return {_values.data() + i * _block_rows * _block_cols,
          static_cast<Eigen::Index>(_block_rows),
          static_cast<Eigen::Index>(_block_cols)};
}

Eigen::Map<BlockDiagonalMatrix::RowMajorMatrix>
BlockDiagonalMatrix::block(const std::size_t i)
{
  mooseAssert(i < _n_blocks, "Block index out of range");
  return {_values.data() + i * _block_rows * _block_cols,
          static_cast<Eigen::Index>(_block_rows),
          static_cast<Eigen::Index>(_block_cols)};
}

RealEigenVector
BlockDiagonalMatrix::operator*(const RealEigenVector & v) const
{
  if (static_cast<std::size_t>(v.size()) != cols())
    mooseError("Cannot multiply a block-diagonal matrix with ",
               cols(),
               " columns by a vector of size ",
               v.size(),
               ".");
  RealEigenVector result(rows());
  for (const auto i : make_range(_n_blocks))
    result.segment(i * _block_rows, _block_rows).noalias() =
        block(i) * v.segment(i * _block_cols, _block_cols);
  return result;
}

RealEigenMatrix
BlockDiagonalMatrix::dense() const
{
  RealEigenMatrix result = RealEigenMatrix::Zero(rows(), cols());
  for (const auto i : make_range(_n_blocks))
    result.block(i * _block_rows, i * _block_cols, _block_rows, _block_cols) = block(i);
  return result;
}

template <>
void
dataStore(std::ostream & stream, BlockDiagonalMatrix & m, void * context)
{
  dataStore(stream, m._n_blocks, context);
  dataStore(stream, m._block_rows, context);
  dataStore(stream, m._block_cols, context);
  dataStore(stream, m._values, context);
}

template <>
void
dataLoad(std::istream & stream, BlockDiagonalMatrix & m, void * context)
{
  dataLoad(stream, m._n_blocks, context);
  dataLoad(stream, m._block_rows, context);
  dataLoad(stream, m._block_cols, context);
  dataLoad(stream, m._values, context);
}
