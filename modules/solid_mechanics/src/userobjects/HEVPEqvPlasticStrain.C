//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HEVPEqvPlasticStrain.h"

registerMooseObject("SolidMechanicsApp", HEVPEqvPlasticStrain);
registerMooseObject("SolidMechanicsApp", ADHEVPEqvPlasticStrain);

template <bool is_ad>
InputParameters
HEVPEqvPlasticStrainTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addClassDescription("User Object to integrate equivalent plastic strain");
  return params;
}

template <bool is_ad>
HEVPEqvPlasticStrainTempl<is_ad>::HEVPEqvPlasticStrainTempl(const InputParameters & parameters)
  : Base(parameters)
{
}

template <bool is_ad>
bool
HEVPEqvPlasticStrainTempl<is_ad>::computeValue(unsigned int qp,
                                               Real dt,
                                               GenericReal<is_ad> & val) const
{
  return computeSubstepValue(qp, dt, _this_old[qp], val);
}

template <bool is_ad>
bool
HEVPEqvPlasticStrainTempl<is_ad>::computeSubstepValue(unsigned int qp,
                                                      Real dt,
                                                      const GenericReal<is_ad> & previous,
                                                      GenericReal<is_ad> & val) const
{
  val = previous + _intvar_rate[qp] * dt;
  return true;
}

template <bool is_ad>
bool
HEVPEqvPlasticStrainTempl<is_ad>::computeDerivative(unsigned int /*qp*/,
                                                    Real dt,
                                                    const std::string & coupled_var_name,
                                                    GenericReal<is_ad> & val) const
{
  val = 0;

  if (_intvar_rate_prop_name == coupled_var_name)
    val = dt;

  return true;
}

template class HEVPEqvPlasticStrainTempl<false>;
template class HEVPEqvPlasticStrainTempl<true>;
