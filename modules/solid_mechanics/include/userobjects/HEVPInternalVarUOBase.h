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
 * Derived classes integrate internal variables
 * Currently only old state is retrieved to use backward Euler
 */
template <bool is_ad>
class HEVPInternalVarUOBaseTempl : public DiscreteElementUserObject
{
public:
  static InputParameters validParams();

  HEVPInternalVarUOBaseTempl(const InputParameters & parameters);

  virtual bool computeValue(unsigned int, Real, GenericReal<is_ad> &) const = 0;
  virtual bool
  computeDerivative(unsigned int, Real, const std::string &, GenericReal<is_ad> &) const = 0;

  /// Integrate from the previous substep, which can depend on the current solution.
  virtual bool computeSubstepValue(unsigned int qp,
                                   Real dt,
                                   const GenericReal<is_ad> & /*previous*/,
                                   GenericReal<is_ad> & val) const
  {
    if constexpr (is_ad)
      mooseError("An AD internal variable must implement computeSubstepValue.");
    return computeValue(qp, dt, val);
  }

protected:
  std::string _intvar_rate_prop_name;
  const GenericMaterialProperty<Real, is_ad> & _intvar_rate;
  const MaterialProperty<Real> & _this_old;
};

using HEVPInternalVarUOBase = HEVPInternalVarUOBaseTempl<false>;
using ADHEVPInternalVarUOBase = HEVPInternalVarUOBaseTempl<true>;
