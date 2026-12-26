//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ThermalFractureIntegral.h"
#include "RankTwoTensor.h"

registerMooseObject("SolidMechanicsApp", ThermalFractureIntegral);
registerMooseObject("SolidMechanicsApp", ADThermalFractureIntegral);

template <bool is_ad>
InputParameters
ThermalFractureIntegralTempl<is_ad>::validParams()
{
  InputParameters params = Material::validParams();
  params.addClassDescription(
      "Calculates summation of the derivative of the eigenstrains with respect to temperature.");
  params.addRequiredCoupledVar("temperature", "Coupled temperature");
  params.addParam<std::vector<MaterialPropertyName>>(
      "eigenstrain_names", {}, "List of eigenstrains to be applied in this strain calculation");
  return params;
}

template <bool is_ad>
ThermalFractureIntegralTempl<is_ad>::ThermalFractureIntegralTempl(
    const InputParameters & parameters)
  : DerivativeMaterialInterface<Material>(parameters),
    _base_name(this->isParamValid("base_name")
                   ? this->template getParam<std::string>("base_name") + "_"
                   : ""),
    _eigenstrain_names(
        this->template getParam<std::vector<MaterialPropertyName>>("eigenstrain_names")),
    _deigenstrain_dT(_eigenstrain_names.size()),
    _total_deigenstrain_dT(
        this->template declareGenericProperty<RankTwoTensor, is_ad>("total_deigenstrain_dT"))
{
  // Get the materials containing the derivatives of the eigenstrains wrt temperature
  VariableName temp_name = this->coupledName("temperature", 0);
  if (_eigenstrain_names.size() == 0)
    mooseWarning("No 'eigenstrain_names' specified for ThermalFractureIntegral when 'temperature' "
                 "is specified");

  for (unsigned int i = 0; i < _deigenstrain_dT.size(); ++i)
    _deigenstrain_dT[i] = &this->template getMaterialPropertyDerivative<RankTwoTensor, is_ad>(
        _base_name + _eigenstrain_names[i], temp_name);
}

template <bool is_ad>
void
ThermalFractureIntegralTempl<is_ad>::computeQpProperties()
{
  _total_deigenstrain_dT[_qp].zero();
  for (unsigned int i = 0; i < _deigenstrain_dT.size(); ++i)
    _total_deigenstrain_dT[_qp] += (*_deigenstrain_dT[i])[_qp];
}

template class ThermalFractureIntegralTempl<false>;
template class ThermalFractureIntegralTempl<true>;
