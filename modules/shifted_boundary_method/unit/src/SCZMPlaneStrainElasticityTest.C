//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCZMPlaneStrainElasticity.h"
#include "gtest/gtest.h"

TEST(SCZMPlaneStrainElasticity, ConsistentProjectedTangent)
{
  SCZM::PlaneStrainElasticity state{};
  state.mu = 1.65;
  state.lambda = 14.85;
  state.grad[0] = {{0.16, -0.07}};
  state.grad[1] = {{0.06, 0.02}};
  state.mean_grad[0] = {{0.11, 0.04}};
  state.mean_grad[1] = {{-0.03, 0.08}};
  const SCZM::ShapeGradient w = {{{0.4, -0.6}}, {{-0.2, 0.7}}};
  const SCZM::ShapeGradient v = {{{-0.3, 0.8}}, {{0.7, -0.1}}};
  // Centered differences of a unit-scale smooth function balance roundoff and
  // truncation at a step of order machine epsilon to the one-third power.
  const Real h = std::cbrt(std::numeric_limits<Real>::epsilon());
  for (bool finite : {false, true})
    for (bool projected : {false, true})
    {
      auto s = state;
      auto test = w, trial = v;
      s.finite = finite;
      if (!projected)
      {
        test.mean = test.local;
        trial.mean = trial.local;
        for (unsigned int k = 0; k < 2; ++k)
          s.mean_grad[k] = s.grad[k];
      }
      ASSERT_TRUE(s.init());
      for (unsigned int j = 0; j < 2; ++j)
      {
        auto plus = s, minus = s;
        for (unsigned int k = 0; k < 2; ++k)
        {
          plus.grad[j].x[k] += h * trial.local.x[k];
          minus.grad[j].x[k] -= h * trial.local.x[k];
          plus.mean_grad[j].x[k] += h * trial.mean.x[k];
          minus.mean_grad[j].x[k] -= h * trial.mean.x[k];
        }
        ASSERT_TRUE(plus.init());
        ASSERT_TRUE(minus.init());
        for (unsigned int i = 0; i < 2; ++i)
        {
          const auto fd = (plus.residual(i, test) - minus.residual(i, test)) / (2 * h);
          EXPECT_NEAR(s.jacobian(i, test, j, trial), fd, 20 * s.lambda * h * h);
          auto identity = s;
          for (unsigned int k = 0; k < 2; ++k)
            identity.grad[k] = identity.mean_grad[k] = {{0, 0}};
          auto linear = identity;
          linear.finite = false;
          ASSERT_TRUE(identity.init());
          EXPECT_NEAR(identity.jacobian(i, test, j, trial),
                      linear.jacobian(i, test, j, trial),
                      16 * s.lambda * std::numeric_limits<Real>::epsilon());
        }
      }
    }
}
