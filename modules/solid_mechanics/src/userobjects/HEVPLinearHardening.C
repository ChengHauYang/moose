//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HEVPLinearHardening.h"

registerMooseObject("SolidMechanicsApp", HEVPLinearHardening);
registerMooseObject("SolidMechanicsApp", ADHEVPLinearHardening);

template <bool is_ad>
InputParameters
HEVPLinearHardeningTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addParam<Real>("yield_stress", "Yield strength");
  params.addParam<Real>("slope", "Linear hardening slope");
  params.addClassDescription("User Object for linear hardening");
  return params;
}

template <bool is_ad>
HEVPLinearHardeningTempl<is_ad>::HEVPLinearHardeningTempl(const InputParameters & parameters)
  : Base(parameters),
    _sig0(this->template getParam<Real>("yield_stress")),
    _slope(this->template getParam<Real>("slope"))
{
}

template <bool is_ad>
bool
HEVPLinearHardeningTempl<is_ad>::computeValue(unsigned int qp, GenericReal<is_ad> & val) const
{
  val = _sig0 + _slope * _intvar[qp];
  return true;
}

template <bool is_ad>
bool
HEVPLinearHardeningTempl<is_ad>::computeDerivative(unsigned int /*qp*/,
                                                   const std::string & coupled_var_name,
                                                   GenericReal<is_ad> & val) const
{
  val = 0;

  if (_intvar_prop_name == coupled_var_name)
    val = _slope;

  return true;
}

template class HEVPLinearHardeningTempl<false>;
template class HEVPLinearHardeningTempl<true>;
