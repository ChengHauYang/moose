//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "HEVPStrengthUOBase.h"

/**
 * This user object classs
 * Computes power law  hardening
 */
template <bool is_ad>
class HEVPRambergOsgoodHardeningTempl : public HEVPStrengthUOBaseTempl<is_ad>
{
  using Base = HEVPStrengthUOBaseTempl<is_ad>;

public:
  static InputParameters validParams();

  HEVPRambergOsgoodHardeningTempl(const InputParameters & parameters);

  bool computeValue(unsigned int, GenericReal<is_ad> &) const override;
  bool computeDerivative(unsigned int, const std::string &, GenericReal<is_ad> &) const override;

protected:
  Real _sig0;
  Real _peeq0;
  Real _exponent;

  using Base::_intvar;
  using Base::_intvar_prop_name;
};

using HEVPRambergOsgoodHardening = HEVPRambergOsgoodHardeningTempl<false>;
using ADHEVPRambergOsgoodHardening = HEVPRambergOsgoodHardeningTempl<true>;
