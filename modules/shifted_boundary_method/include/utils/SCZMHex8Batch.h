//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once
#include "SCZMHex8Point.h"
#include <memory>
#include <vector>

namespace SCZM
{
struct HexMaterial
{
  bool finite;
  Real mu, lambda, kn, kt;
};

struct HexWorkPoint
{
  std::size_t first_shape, first_master, first_row, first_matrix;
  unsigned width, grain;
  std::size_t material_point;
  bool cohesive;
  Real weight, normal[3];
};

/// Immutable integration and communication layout for the physical patches owned by this rank.
struct HexBatch
{
  std::vector<HexWorkPoint> points;
  std::vector<HexBasis> basis;
  std::vector<unsigned> master;
  std::size_t rows = 0, entries = 0, bulk_points = 0;
};

class HexDeviceBatch
{
public:
  virtual ~HexDeviceBatch() = default;
  virtual std::string memoryDevice() const = 0;
  virtual bool project(const std::vector<Real> & u, Real *& input, std::size_t count) = 0;
  virtual bool evaluate(const std::vector<Real> & u,
                        HexMaterial material,
                        HexConstitutiveResponse cp,
                        bool residual,
                        bool tangent,
                        std::vector<Real> & r,
                        std::vector<Real> & k) = 0;
};
#ifdef MOOSE_KOKKOS_ENABLED
std::unique_ptr<HexDeviceBatch> makeHexDeviceBatch(const HexBatch & batch, std::size_t ndof);
#endif
}
