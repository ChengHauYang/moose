//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "gtest/gtest.h"

#include "BlockDiagonalMatrix.h"

#include <sstream>

namespace
{
/// Two different 2 x 3 blocks
BlockDiagonalMatrix
makeMatrix()
{
  BlockDiagonalMatrix m;
  m.setZero(2, 2, 3);
  for (const auto i : make_range(m.size()))
    m.data()[i] = i + 1;
  return m;
}
}

TEST(BlockDiagonalMatrix, layout)
{
  const auto m = makeMatrix();
  EXPECT_EQ(m.numBlocks(), 2);
  EXPECT_EQ(m.blockRows(), 2);
  EXPECT_EQ(m.blockCols(), 3);
  EXPECT_EQ(m.rows(), 4);
  EXPECT_EQ(m.cols(), 6);
  EXPECT_EQ(m.size(), 12);

  RealEigenMatrix expected(4, 6);
  expected << 1, 2, 3, 0, 0, 0, //
      4, 5, 6, 0, 0, 0,         //
      0, 0, 0, 7, 8, 9,         //
      0, 0, 0, 10, 11, 12;
  EXPECT_EQ(m.dense(), expected);
  EXPECT_EQ(m.block(1)(1, 0), 10);
}

TEST(BlockDiagonalMatrix, product)
{
  const auto m = makeMatrix();
  RealEigenVector v(6);
  v << 1, -2, 3, 4, 5, -6;
  EXPECT_EQ(m * v, m.dense() * v);
  EXPECT_THROW(m * RealEigenVector::Ones(3), std::exception);
}

TEST(BlockDiagonalMatrix, storeLoad)
{
  auto m = makeMatrix();
  std::stringstream stream;
  dataStore(stream, m, nullptr);
  BlockDiagonalMatrix loaded;
  dataLoad(stream, loaded, nullptr);
  EXPECT_EQ(loaded.numBlocks(), 2);
  EXPECT_EQ(loaded.dense(), m.dense());
}
