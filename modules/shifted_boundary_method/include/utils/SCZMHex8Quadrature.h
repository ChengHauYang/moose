//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MooseTypes.h"
#include <array>
#include <istream>
#include <vector>

namespace SCZM
{
using Vec3 = std::array<Real, 3>;
struct Hex8Shape
{
  Real value;
  Vec3 grad;
};
struct Hex8Master
{
  subdomain_id_type grain;
  std::array<unsigned int, 3> vertex;
};
struct Hex8Point
{
  Vec3 x;
  Real weight;
};
struct Hex8Patch
{
  unsigned int grain;
  unsigned int neighbor;
  std::array<unsigned int, 3> cell;
  Vec3 normal;
  Real measure = 0;
  std::vector<unsigned int> masters;
  std::vector<Hex8Point> points;
  // Point-major rows. For a cohesive patch value is N+ - N- and grad is the
  // average of the two raw gradients, both evaluated at the same physical point.
  std::vector<Hex8Shape> shapes;
  std::vector<Vec3> mean_gradient;
};

/// Precomputed integration on the fixed unit Cartesian reference grid. All indices
/// in a patch refer to independent grainwise masters, including on gained volumes.
struct Hex8Quadrature
{
  explicit Hex8Quadrature(std::istream & input);
  unsigned int n;
  std::vector<Hex8Master> masters;
  std::vector<Hex8Patch> patches;
};
}
