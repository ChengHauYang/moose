//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosSCZMStabilizationData.h"

/**
 * Test-only weighted-traction prepass data with equal side weights, the control against which the
 * automatic weighting is compared. KokkosSCZMStabilizationData weights the side tractions by
 * w_p = a_n / (a_p + a_n), with side scales a = kappa_N |face| / V, and sets
 * beta = 2 gamma a_p a_n / (a_p + a_n) = 2 gamma (w_p^2 a_p + w_n^2 a_n). This object keeps the
 * same gamma and side scales but uses w_p = w_n = 1/2, for which the same rule gives beta = gamma
 * (a_p + a_n) / 2. On a uniform mesh of one material the two coincide; across a stiffness contrast
 * the control lets beta follow the stiff side.
 *
 * The control changes two things at once. side_weights and beta_mean change one of them at a time:
 * side_weights = automatic keeps w_p = a_n / (a_p + a_n), and beta_mean = harmonic keeps
 * beta = 2 gamma a_p a_n / (a_p + a_n). The defaults give the control above; automatic with
 * harmonic reproduces KokkosSCZMStabilizationData.
 */
class KokkosSCZMArithmeticStabilizationData : public KokkosSCZMStabilizationData
{
public:
  static InputParameters validParams();

  KokkosSCZMArithmeticStabilizationData(const InputParameters & parameters);

protected:
  void adjustStabilizationParameters() override;

  /// Whether to replace the automatic side weights by 1/2
  const bool _equal_weights;
  /// Whether to replace the harmonic beta by gamma (a_p + a_n) / 2
  const bool _arithmetic_beta;
};
