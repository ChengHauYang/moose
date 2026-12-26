//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "DiscreteElementUserObject.h"
#include "RankTwoTensor.h"
#include "RankFourTensor.h"

/**
 * This user object is a pure virtual base classs
 * Derived classes computes flow rate, direction and derivatives
 */
template <bool is_ad>
class HEVPFlowRateUOBaseTempl : public DiscreteElementUserObject
{
public:
  static InputParameters validParams();

  HEVPFlowRateUOBaseTempl(const InputParameters & parameters);

  virtual bool computeValue(unsigned int, GenericReal<is_ad> &) const = 0;
  virtual bool computeDirection(unsigned int, GenericRankTwoTensor<is_ad> &) const = 0;
  virtual bool computeDerivative(unsigned int, const std::string &, GenericReal<is_ad> &) const = 0;
  virtual bool computeTensorDerivative(unsigned int,
                                       const std::string &,
                                       GenericRankTwoTensor<is_ad> &) const = 0;

protected:
  std::string _strength_prop_name;

  /// Base name of the material system
  const std::string _base_name;
  const GenericMaterialProperty<Real, is_ad> & _strength;
  std::string _pk2_prop_name;
  const GenericMaterialProperty<RankTwoTensor, is_ad> & _pk2;
  const GenericMaterialProperty<RankTwoTensor, is_ad> & _ce;
};

using HEVPFlowRateUOBase = HEVPFlowRateUOBaseTempl<false>;
using ADHEVPFlowRateUOBase = HEVPFlowRateUOBaseTempl<true>;
