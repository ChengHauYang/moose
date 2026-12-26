//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "HEVPFlowRateUOBase.h"

/**
 * This user object classs
 * Computes flow rate based on power law and
 * Direction based on J2
 */
template <bool is_ad>
class HEVPFlowRatePowerLawJ2Templ : public HEVPFlowRateUOBaseTempl<is_ad>
{
  using Base = HEVPFlowRateUOBaseTempl<is_ad>;

public:
  static InputParameters validParams();

  HEVPFlowRatePowerLawJ2Templ(const InputParameters & parameters);

  bool computeValue(unsigned int, GenericReal<is_ad> &) const override;
  bool computeDirection(unsigned int, GenericRankTwoTensor<is_ad> &) const override;
  bool computeDerivative(unsigned int, const std::string &, GenericReal<is_ad> &) const override;
  bool computeTensorDerivative(unsigned int,
                               const std::string &,
                               GenericRankTwoTensor<is_ad> &) const override;

protected:
  Real _ref_flow_rate;
  Real _flow_rate_exponent;
  Real _flow_rate_tol;

  GenericRankTwoTensor<is_ad> computePK2Deviatoric(const GenericRankTwoTensor<is_ad> &,
                                                   const GenericRankTwoTensor<is_ad> &) const;
  GenericReal<is_ad> computeEqvStress(const GenericRankTwoTensor<is_ad> &,
                                      const GenericRankTwoTensor<is_ad> &) const;

  using Base::_ce;
  using Base::_pk2;
  using Base::_pk2_prop_name;
  using Base::_strength;
  using Base::_strength_prop_name;
};

using HEVPFlowRatePowerLawJ2 = HEVPFlowRatePowerLawJ2Templ<false>;
using ADHEVPFlowRatePowerLawJ2 = HEVPFlowRatePowerLawJ2Templ<true>;
