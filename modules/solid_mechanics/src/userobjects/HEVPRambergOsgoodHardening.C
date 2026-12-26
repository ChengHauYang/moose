//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HEVPRambergOsgoodHardening.h"

registerMooseObject("SolidMechanicsApp", HEVPRambergOsgoodHardening);
registerMooseObject("SolidMechanicsApp", ADHEVPRambergOsgoodHardening);

template <bool is_ad>
InputParameters
HEVPRambergOsgoodHardeningTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addParam<Real>("yield_stress", "Yield strength");
  params.addRequiredParam<Real>("reference_plastic_strain", "Reference plastic strain value");
  params.addRequiredParam<Real>("hardening_exponent", "The hardening exponent value");
  params.addClassDescription("User object for Ramberg-Osgood hardening power law hardening");

  return params;
}

template <bool is_ad>
HEVPRambergOsgoodHardeningTempl<is_ad>::HEVPRambergOsgoodHardeningTempl(
    const InputParameters & parameters)
  : Base(parameters),
    _sig0(this->template getParam<Real>("yield_stress")),
    _peeq0(this->template getParam<Real>("reference_plastic_strain")),
    _exponent(this->template getParam<Real>("hardening_exponent"))
{
}

template <bool is_ad>
bool
HEVPRambergOsgoodHardeningTempl<is_ad>::computeValue(unsigned int qp,
                                                     GenericReal<is_ad> & val) const
{
  using std::pow;
  val = _sig0 * pow(_intvar[qp] / _peeq0 + 1.0, _exponent);
  return true;
}

template <bool is_ad>
bool
HEVPRambergOsgoodHardeningTempl<is_ad>::computeDerivative(unsigned int qp,
                                                          const std::string & coupled_var_name,
                                                          GenericReal<is_ad> & val) const
{
  using std::pow;
  val = 0;

  if (_intvar_prop_name == coupled_var_name)
    val = _sig0 * _exponent / _peeq0 * pow(_intvar[qp] / _peeq0 + 1.0, _exponent - 1.0);

  return true;
}

template class HEVPRambergOsgoodHardeningTempl<false>;
template class HEVPRambergOsgoodHardeningTempl<true>;
