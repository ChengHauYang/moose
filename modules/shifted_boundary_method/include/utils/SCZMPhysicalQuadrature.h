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
struct PhysicalShape
{
  Real value;
  Vec3 grad;
};
struct PhysicalMaster
{
  subdomain_id_type grain;
  Vec3 position;
};
struct PhysicalPoint
{
  Vec3 x;
  Real weight;
};
struct PhysicalPatch
{
  unsigned int grain;
  unsigned int neighbor;
  Vec3 normal;
  Real measure = 0;
  std::vector<unsigned int> masters;
  std::vector<PhysicalPoint> points;
  // Point-major rows. For a cohesive patch value is N+ - N- and grad is the
  // average of the two raw gradients, both evaluated at the same physical point.
  std::vector<PhysicalShape> shapes;
  std::vector<Vec3> mean_gradient;
};

/// Physical quadrature and basis data composed with grainwise extension constraints.
struct PhysicalQuadrature
{
  explicit PhysicalQuadrature(std::istream & input);
  unsigned int dimension;
  std::vector<PhysicalMaster> masters;
  std::vector<PhysicalPatch> patches;
};
}
