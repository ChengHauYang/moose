//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "CrystalPlasticitySlipResistance.h"

template <bool is_ad>
InputParameters
CrystalPlasticitySlipResistanceTempl<is_ad>::validParams()
{
  InputParameters params = CrystalPlasticityUOBase::validParams();
  params.addClassDescription("Crystal plasticity slip resistance base class.  Override the virtual "
                             "functions in your class");
  return params;
}

template <bool is_ad>
CrystalPlasticitySlipResistanceTempl<is_ad>::CrystalPlasticitySlipResistanceTempl(
    const InputParameters & parameters)
  : CrystalPlasticityUOBase(parameters)
{
}

template class CrystalPlasticitySlipResistanceTempl<false>;
template class CrystalPlasticitySlipResistanceTempl<true>;
