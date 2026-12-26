//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HEVPInternalVarRateUOBase.h"

template <bool is_ad>
InputParameters
HEVPInternalVarRateUOBaseTempl<is_ad>::validParams()
{
  InputParameters params = DiscreteElementUserObject::validParams();
  params.addParam<std::string>(
      "flow_rate_prop_name",
      "Name of flow rate property: Same as the flow rate user object name specified in input file");
  params.addClassDescription("User Object");
  return params;
}

template <bool is_ad>
HEVPInternalVarRateUOBaseTempl<is_ad>::HEVPInternalVarRateUOBaseTempl(
    const InputParameters & parameters)
  : DiscreteElementUserObject(parameters),
    _flow_rate_prop_name(this->template getParam<std::string>("flow_rate_prop_name")),
    _flow_rate(this->template getGenericMaterialPropertyByName<Real, is_ad>(_flow_rate_prop_name))
{
}

template class HEVPInternalVarRateUOBaseTempl<false>;
template class HEVPInternalVarRateUOBaseTempl<true>;
