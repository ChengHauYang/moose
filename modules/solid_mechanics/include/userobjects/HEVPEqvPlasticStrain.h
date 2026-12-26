//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "HEVPInternalVarUOBase.h"

/**
 * This user object classs
 * Computes equivalent plastic strain
 */
template <bool is_ad>
class HEVPEqvPlasticStrainTempl : public HEVPInternalVarUOBaseTempl<is_ad>
{
  using Base = HEVPInternalVarUOBaseTempl<is_ad>;

public:
  static InputParameters validParams();

  HEVPEqvPlasticStrainTempl(const InputParameters & parameters);

  bool computeValue(unsigned int, Real, GenericReal<is_ad> &) const override;
  bool computeSubstepValue(unsigned int qp,
                           Real dt,
                           const GenericReal<is_ad> & previous,
                           GenericReal<is_ad> & val) const override;
  bool
  computeDerivative(unsigned int, Real, const std::string &, GenericReal<is_ad> &) const override;

  using Base::_intvar_rate;
  using Base::_intvar_rate_prop_name;
  using Base::_this_old;
};

using HEVPEqvPlasticStrain = HEVPEqvPlasticStrainTempl<false>;
using ADHEVPEqvPlasticStrain = HEVPEqvPlasticStrainTempl<true>;
