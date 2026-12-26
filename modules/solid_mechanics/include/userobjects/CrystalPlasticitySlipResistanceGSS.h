//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "CrystalPlasticitySlipResistance.h"

/**
 * Phenomenological constitutive model slip resistance userobject class.
 */
template <bool is_ad>
class CrystalPlasticitySlipResistanceGSSTempl : public CrystalPlasticitySlipResistanceTempl<is_ad>
{
  using Base = CrystalPlasticitySlipResistanceTempl<is_ad>;

public:
  static InputParameters validParams();

  CrystalPlasticitySlipResistanceGSSTempl(const InputParameters & parameters);

  virtual bool calcSlipResistance(unsigned int qp, std::vector<GenericReal<is_ad>> & val) const;

protected:
  const GenericMaterialProperty<std::vector<Real>, is_ad> & _mat_prop_state_var;

  using Base::_name;
  using Base::_variable_size;
};

using CrystalPlasticitySlipResistanceGSS = CrystalPlasticitySlipResistanceGSSTempl<false>;
using ADCrystalPlasticitySlipResistanceGSS = CrystalPlasticitySlipResistanceGSSTempl<true>;
