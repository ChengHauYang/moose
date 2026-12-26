//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "TwoPhaseStressMaterial.h"
#include "RankTwoTensor.h"
#include "RankFourTensor.h"

registerMooseObject("SolidMechanicsApp", TwoPhaseStressMaterial);
registerMooseObject("SolidMechanicsApp", ADTwoPhaseStressMaterial);

template <bool is_ad>
InputParameters
TwoPhaseStressMaterialTempl<is_ad>::validParams()
{
  InputParameters params = Material::validParams();
  params.addClassDescription("Compute a global stress in a two phase model");
  params.addParam<MaterialPropertyName>(
      "h", "h", "Switching Function Material that provides h(eta)");
  params.addRequiredParam<std::string>("base_A", "Base name for the Phase A strain.");
  params.addRequiredParam<std::string>("base_B", "Base name for the Phase B strain.");
  params.addParam<std::string>("base_name", "Base name for the computed global stress (optional).");
  return params;
}

template <bool is_ad>
TwoPhaseStressMaterialTempl<is_ad>::TwoPhaseStressMaterialTempl(const InputParameters & parameters)
  : DerivativeMaterialInterface<Material>(parameters),
    _h_eta(this->template getGenericMaterialProperty<Real, is_ad>("h")),

    _base_A(this->template getParam<std::string>("base_A") + "_"),
    _stress_A(
        this->template getGenericMaterialPropertyByName<RankTwoTensor, is_ad>(_base_A + "stress")),
    _dstress_dstrain_A(is_ad ? nullptr
                             : &this->template getMaterialPropertyByName<RankFourTensor>(
                                   _base_A + "Jacobian_mult")),

    _base_B(this->template getParam<std::string>("base_B") + "_"),
    _stress_B(
        this->template getGenericMaterialPropertyByName<RankTwoTensor, is_ad>(_base_B + "stress")),
    _dstress_dstrain_B(is_ad ? nullptr
                             : &this->template getMaterialPropertyByName<RankFourTensor>(
                                   _base_B + "Jacobian_mult")),

    _base_name(this->isParamValid("base_name")
                   ? this->template getParam<std::string>("base_name") + "_"
                   : ""),
    _stress(this->template declareGenericProperty<RankTwoTensor, is_ad>(_base_name + "stress")),
    _dstress_dstrain(
        is_ad ? nullptr
              : &this->template declareProperty<RankFourTensor>(_base_name + "Jacobian_mult")),
    _global_extra_stress(
        this->template getDefaultMaterialProperty<RankTwoTensor, is_ad>("extra_stress"))
{
}

template <bool is_ad>
void
TwoPhaseStressMaterialTempl<is_ad>::computeQpProperties()
{
  _stress[_qp] = _h_eta[_qp] * _stress_B[_qp] + (1.0 - _h_eta[_qp]) * _stress_A[_qp];

  // Add in global extra stress
  _stress[_qp] += _global_extra_stress[_qp];

  if constexpr (!is_ad)
    (*_dstress_dstrain)[_qp] =
        _h_eta[_qp] * (*_dstress_dstrain_B)[_qp] + (1.0 - _h_eta[_qp]) * (*_dstress_dstrain_A)[_qp];
}

template class TwoPhaseStressMaterialTempl<false>;
template class TwoPhaseStressMaterialTempl<true>;
