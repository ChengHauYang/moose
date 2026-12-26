//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "HEVPInternalVarRateUOBase.h"

/**
 * This user object classs
 * Computes equivalent plastic strain rate
 */
template <bool is_ad>
class HEVPEqvPlasticStrainRateTempl : public HEVPInternalVarRateUOBaseTempl<is_ad>
{
  using Base = HEVPInternalVarRateUOBaseTempl<is_ad>;

public:
  static InputParameters validParams();

  HEVPEqvPlasticStrainRateTempl(const InputParameters & parameters);

  bool computeValue(unsigned int, GenericReal<is_ad> &) const override;
  bool computeDerivative(unsigned int, const std::string &, GenericReal<is_ad> &) const override;

protected:
  Real _h;

  using Base::_flow_rate;
  using Base::_flow_rate_prop_name;
};

using HEVPEqvPlasticStrainRate = HEVPEqvPlasticStrainRateTempl<false>;
using ADHEVPEqvPlasticStrainRate = HEVPEqvPlasticStrainRateTempl<true>;
