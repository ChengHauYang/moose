//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "CrystalPlasticitySlipResistanceGSS.h"

registerMooseObject("SolidMechanicsApp", CrystalPlasticitySlipResistanceGSS);
registerMooseObject("SolidMechanicsApp", ADCrystalPlasticitySlipResistanceGSS);

template <bool is_ad>
InputParameters
CrystalPlasticitySlipResistanceGSSTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addParam<std::string>("uo_state_var_name",
                               "Name of state variable property: Same as "
                               "state variable user object specified in input "
                               "file.");
  params.addClassDescription("Phenomenological constitutive models' slip resistance base class.  "
                             "Override the virtual functions in your class");
  return params;
}

template <bool is_ad>
CrystalPlasticitySlipResistanceGSSTempl<is_ad>::CrystalPlasticitySlipResistanceGSSTempl(
    const InputParameters & parameters)
  : Base(parameters),
    _mat_prop_state_var(this->template getGenericMaterialProperty<std::vector<Real>, is_ad>(
        parameters.get<std::string>("uo_state_var_name")))
{
}

template <bool is_ad>
bool
CrystalPlasticitySlipResistanceGSSTempl<is_ad>::calcSlipResistance(
    unsigned int qp, std::vector<GenericReal<is_ad>> & val) const
{
  for (unsigned int i = 0; i < _variable_size; ++i)
    val[i] = _mat_prop_state_var[qp][i];

  return true;
}

template class CrystalPlasticitySlipResistanceGSSTempl<false>;
template class CrystalPlasticitySlipResistanceGSSTempl<true>;
