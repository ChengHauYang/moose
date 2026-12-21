//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "DataIO.h"
#include "MooseError.h"
#include "MooseTypes.h"

#include <vector>

class BlockDiagonalMatrix;

// Declared ahead of the class: clang does not tie a later declaration to the specialization the
// class befriends, and would instantiate the primary template's static_assert instead.
template <>
void dataStore(std::ostream & stream, BlockDiagonalMatrix & m, void * context);
template <>
void dataLoad(std::istream & stream, BlockDiagonalMatrix & m, void * context);

/**
 * A block-diagonal matrix of equally sized dense blocks, storing only the blocks.
 *
 * It holds a derivative that couples values only within each of several independent sites, e.g. the
 * derivative of one vector per site with respect to another. The rows run over the sites and then
 * over the block rows, and the columns likewise, so an array variable it multiplies lists all
 * components of the first site, then all components of the second, and so on.
 *
 * Being a distinct type, it cannot be requested as a RealEigenMatrix material property, whose
 * consumers would take the stacked blocks for a full matrix.
 */
class BlockDiagonalMatrix
{
public:
  using RowMajorMatrix = Eigen::Matrix<Real, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>;

  BlockDiagonalMatrix() = default;

  /// Set the number of blocks and their size, and all values to zero
  void setZero(std::size_t n_blocks, std::size_t block_rows, std::size_t block_cols);

  std::size_t numBlocks() const { return _n_blocks; }
  std::size_t blockRows() const { return _block_rows; }
  std::size_t blockCols() const { return _block_cols; }

  /// Size of the full matrix
  std::size_t rows() const { return _n_blocks * _block_rows; }
  std::size_t cols() const { return _n_blocks * _block_cols; }

  /// Number of stored values
  std::size_t size() const { return _values.size(); }

  ///@{ The stored values: the blocks one after the other, each row-major
  const Real * data() const { return _values.data(); }
  Real * data() { return _values.data(); }
  ///@}

  ///@{ Block \p i
  Eigen::Map<const RowMajorMatrix> block(std::size_t i) const;
  Eigen::Map<RowMajorMatrix> block(std::size_t i);
  ///@}

  /// Product with a vector of cols() values
  RealEigenVector operator*(const RealEigenVector & v) const;

  /// The full rows() x cols() matrix, including the zeros
  RealEigenMatrix dense() const;

private:
  std::size_t _n_blocks = 0;
  std::size_t _block_rows = 0;
  std::size_t _block_cols = 0;
  std::vector<Real> _values;

  friend void dataStore<BlockDiagonalMatrix>(std::ostream &, BlockDiagonalMatrix &, void *);
  friend void dataLoad<BlockDiagonalMatrix>(std::istream &, BlockDiagonalMatrix &, void *);
};

/**
 * A site-major vector, holding all values of the first site, then all of the second, and so on,
 * viewed as an \p n_sites x (size / n_sites) row-major matrix: row i holds the values of site i.
 */
inline Eigen::Map<const BlockDiagonalMatrix::RowMajorMatrix>
siteMajorView(const RealEigenVector & v, const std::size_t n_sites)
{
  mooseAssert(n_sites > 0 && static_cast<std::size_t>(v.size()) % n_sites == 0,
              "The values do not split into the sites");
  return {
      v.data(), static_cast<Eigen::Index>(n_sites), v.size() / static_cast<Eigen::Index>(n_sites)};
}
