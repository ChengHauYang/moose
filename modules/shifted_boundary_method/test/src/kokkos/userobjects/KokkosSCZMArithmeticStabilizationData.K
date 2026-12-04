//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosSCZMArithmeticStabilizationData.h"

registerKokkosInterfaceUserObject("ShiftedBoundaryMethodTestApp",
                                  KokkosSCZMArithmeticStabilizationData);

InputParameters
KokkosSCZMArithmeticStabilizationData::validParams()
{
  auto params = KokkosSCZMStabilizationData::validParams();
  params.addClassDescription("Test-only weighted-traction prepass data that weights the side "
                             "tractions equally, as a control for the automatic weights.");
  params.addParam<MooseEnum>("side_weights",
                             MooseEnum("equal automatic", "equal"),
                             "Side weights: 1/2 each, or the automatic a_n / (a_p + a_n)");
  params.addParam<MooseEnum>("beta_mean",
                             MooseEnum("arithmetic harmonic", "arithmetic"),
                             "Mean of the side scales in beta: gamma (a_p + a_n) / 2, or the "
                             "automatic 2 gamma a_p a_n / (a_p + a_n)");
  return params;
}

KokkosSCZMArithmeticStabilizationData::KokkosSCZMArithmeticStabilizationData(
    const InputParameters & parameters)
  : KokkosSCZMStabilizationData(parameters),
    _equal_weights(getParam<MooseEnum>("side_weights") == "equal"),
    _arithmetic_beta(getParam<MooseEnum>("beta_mean") == "arithmetic")
{
}

void
KokkosSCZMArithmeticStabilizationData::adjustStabilizationParameters()
{
  const Real gamma = _settings.gamma;
  for (const auto i : index_range(_stabilization_beta))
  {
    // Invert w_p = a_n / (a_p + a_n) and beta = 2 gamma a_p a_n / (a_p + a_n) for the side scales:
    // beta / (2 gamma) = a_p w_p = a_n w_n
    const Real w_p = _primary_weight(i);
    const Real series = _stabilization_beta(i) / (2.0 * gamma);
    const Real a_p = series / w_p;
    const Real a_n = series / (1.0 - w_p);
    if (_equal_weights)
      _primary_weight(i) = 0.5;
    if (_arithmetic_beta)
      _stabilization_beta(i) = 0.5 * gamma * (a_p + a_n);
  }
}
