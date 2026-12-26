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
 * Derived classes computes material resistances and derivatives
 */
template <bool is_ad>
class HEVPStrengthUOBaseTempl : public DiscreteElementUserObject
{
public:
  static InputParameters validParams();

  HEVPStrengthUOBaseTempl(const InputParameters & parameters);

  virtual bool computeValue(unsigned int, GenericReal<is_ad> &) const = 0;
  virtual bool computeDerivative(unsigned int, const std::string &, GenericReal<is_ad> &) const = 0;

protected:
  std::string _intvar_prop_name;
  const GenericMaterialProperty<Real, is_ad> & _intvar;
};

using HEVPStrengthUOBase = HEVPStrengthUOBaseTempl<false>;
using ADHEVPStrengthUOBase = HEVPStrengthUOBaseTempl<true>;
