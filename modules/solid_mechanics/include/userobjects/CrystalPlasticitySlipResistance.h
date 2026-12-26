//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "CrystalPlasticityUOBase.h"

/**
 * Crystal plasticity slip resistance userobject class.
 * The virtual functions written below must be
 * over-ridden in derived classes to provide actual values.
 */
template <bool is_ad>
class CrystalPlasticitySlipResistanceTempl : public CrystalPlasticityUOBase
{
public:
  static InputParameters validParams();

  CrystalPlasticitySlipResistanceTempl(const InputParameters & parameters);

  virtual bool calcSlipResistance(unsigned int qp, std::vector<GenericReal<is_ad>> & val) const = 0;
};

using CrystalPlasticitySlipResistance = CrystalPlasticitySlipResistanceTempl<false>;
using ADCrystalPlasticitySlipResistance = CrystalPlasticitySlipResistanceTempl<true>;
