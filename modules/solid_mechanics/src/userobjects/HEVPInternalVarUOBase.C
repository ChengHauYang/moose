//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HEVPInternalVarUOBase.h"

template <bool is_ad>
InputParameters
HEVPInternalVarUOBaseTempl<is_ad>::validParams()
{
  InputParameters params = DiscreteElementUserObject::validParams();
  params.addParam<std::string>(
      "intvar_rate_prop_name",
      "Name of internal variable property: Same as internal variable rate user object");
  params.addClassDescription("User Object to integrate internal variable");
  return params;
}

template <bool is_ad>
HEVPInternalVarUOBaseTempl<is_ad>::HEVPInternalVarUOBaseTempl(const InputParameters & parameters)
  : DiscreteElementUserObject(parameters),
    _intvar_rate_prop_name(this->template getParam<std::string>("intvar_rate_prop_name")),
    _intvar_rate(
        this->template getGenericMaterialPropertyByName<Real, is_ad>(_intvar_rate_prop_name)),
    _this_old(getMaterialPropertyOldByName<Real>(_name))
{
}

template class HEVPInternalVarUOBaseTempl<false>;
template class HEVPInternalVarUOBaseTempl<true>;
