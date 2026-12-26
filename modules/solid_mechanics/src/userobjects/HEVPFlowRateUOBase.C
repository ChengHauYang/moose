//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HEVPFlowRateUOBase.h"

template <bool is_ad>
InputParameters
HEVPFlowRateUOBaseTempl<is_ad>::validParams()
{
  InputParameters params = DiscreteElementUserObject::validParams();
  params.addParam<std::string>(
      "strength_prop_name",
      "Name of strength property: Same as strength user object specified in input file");
  params.addParam<std::string>("base_name", "Base name of tensor properties to fetch");
  params.addClassDescription("User object to evaluate flow rate");

  return params;
}

template <bool is_ad>
HEVPFlowRateUOBaseTempl<is_ad>::HEVPFlowRateUOBaseTempl(const InputParameters & parameters)
  : DiscreteElementUserObject(parameters),
    _strength_prop_name(this->template getParam<std::string>("strength_prop_name")),
    _base_name(this->isParamValid("base_name")
                   ? this->template getParam<std::string>("base_name") + "_"
                   : ""),
    _strength(this->template getGenericMaterialPropertyByName<Real, is_ad>(_strength_prop_name)),
    _pk2_prop_name(_base_name + "pk2"),
    _pk2(this->template getGenericMaterialPropertyByName<RankTwoTensor, is_ad>(_pk2_prop_name)),
    _ce(this->template getGenericMaterialPropertyByName<RankTwoTensor, is_ad>(_base_name + "ce"))
{
}

template class HEVPFlowRateUOBaseTempl<false>;
template class HEVPFlowRateUOBaseTempl<true>;
