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

/**
 * This user object is a pure virtual base classs
 * Derived classes computes internal variable rate and derivatives
 */
template <bool is_ad>
class HEVPInternalVarRateUOBaseTempl : public DiscreteElementUserObject
{
public:
  static InputParameters validParams();

  HEVPInternalVarRateUOBaseTempl(const InputParameters & parameters);

  virtual bool computeValue(unsigned int, GenericReal<is_ad> &) const = 0;
  virtual bool computeDerivative(unsigned int, const std::string &, GenericReal<is_ad> &) const = 0;

protected:
  std::string _flow_rate_prop_name;
  const GenericMaterialProperty<Real, is_ad> & _flow_rate;
};

using HEVPInternalVarRateUOBase = HEVPInternalVarRateUOBaseTempl<false>;
using ADHEVPInternalVarRateUOBase = HEVPInternalVarRateUOBaseTempl<true>;
