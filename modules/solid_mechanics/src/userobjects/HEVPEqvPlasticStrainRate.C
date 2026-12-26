//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HEVPEqvPlasticStrainRate.h"

registerMooseObject("SolidMechanicsApp", HEVPEqvPlasticStrainRate);
registerMooseObject("SolidMechanicsApp", ADHEVPEqvPlasticStrainRate);

template <bool is_ad>
InputParameters
HEVPEqvPlasticStrainRateTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addParam<Real>("h_scaling", 1.0, "Scaling parameter");
  params.addClassDescription("User Object computing equivalent plastic strain rate");
  return params;
}

template <bool is_ad>
HEVPEqvPlasticStrainRateTempl<is_ad>::HEVPEqvPlasticStrainRateTempl(
    const InputParameters & parameters)
  : Base(parameters), _h(this->template getParam<Real>("h_scaling"))
{
}

template <bool is_ad>
bool
HEVPEqvPlasticStrainRateTempl<is_ad>::computeValue(unsigned int qp, GenericReal<is_ad> & val) const
{
  val = _h * _flow_rate[qp];
  return true;
}

template <bool is_ad>
bool
HEVPEqvPlasticStrainRateTempl<is_ad>::computeDerivative(unsigned int /*qp*/,
                                                        const std::string & coupled_var_name,
                                                        GenericReal<is_ad> & val) const
{
  val = 0;

  if (_flow_rate_prop_name == coupled_var_name)
    val = _h;

  return true;
}

template class HEVPEqvPlasticStrainRateTempl<false>;
template class HEVPEqvPlasticStrainRateTempl<true>;
