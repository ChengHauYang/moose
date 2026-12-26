//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HEVPStrengthUOBase.h"

template <bool is_ad>
InputParameters
HEVPStrengthUOBaseTempl<is_ad>::validParams()
{
  InputParameters params = DiscreteElementUserObject::validParams();
  params.addParam<std::string>("intvar_prop_name",
                               "Name of internal variable property to "
                               "calculate material resistance: Same as "
                               "internal variable user object");
  params.addClassDescription("User Object to compute material resistance");
  return params;
}

template <bool is_ad>
HEVPStrengthUOBaseTempl<is_ad>::HEVPStrengthUOBaseTempl(const InputParameters & parameters)
  : DiscreteElementUserObject(parameters),
    _intvar_prop_name(this->template getParam<std::string>("intvar_prop_name")),
    _intvar(this->template getGenericMaterialPropertyByName<Real, is_ad>(_intvar_prop_name))
{
}

template class HEVPStrengthUOBaseTempl<false>;
template class HEVPStrengthUOBaseTempl<true>;
