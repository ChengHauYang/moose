//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "VolumeDeformGradCorrectedStress.h"

registerMooseObject("SolidMechanicsApp", VolumeDeformGradCorrectedStress);
registerMooseObject("SolidMechanicsApp", ADVolumeDeformGradCorrectedStress);

template <bool is_ad>
InputParameters
VolumeDeformGradCorrectedStressTempl<is_ad>::validParams()
{
  InputParameters params = Material::validParams();
  params.addClassDescription(
      "Transforms stress with volumetric term from previous configuration to this configuration");
  params.addRequiredParam<MaterialPropertyName>("pre_stress_name",
                                                "Name of stress variable from previous config.");
  params.addRequiredParam<MaterialPropertyName>("deform_grad_name",
                                                "Name of deformation gradient variable");
  params.addParam<MaterialPropertyName>("pre_jacobian_name",
                                        "Name of Jacobian variable from previous config.");
  params.addRequiredParam<MaterialPropertyName>("stress_name", "Name of stress variable");
  params.addParam<MaterialPropertyName>("jacobian_name", "Name of Jacobian variable");
  return params;
}

template <bool is_ad>
VolumeDeformGradCorrectedStressTempl<is_ad>::VolumeDeformGradCorrectedStressTempl(
    const InputParameters & parameters)
  : DerivativeMaterialInterface<Material>(parameters),
    _pre_stress(this->template getGenericMaterialProperty<RankTwoTensor, is_ad>("pre_stress_name")),
    _deformation_gradient(
        this->template getGenericMaterialProperty<RankTwoTensor, is_ad>("deform_grad_name")),
    _pre_Jacobian_mult(
        this->isParamValid("pre_jacobian_name")
            ? &this->template getGenericMaterialProperty<RankFourTensor, is_ad>("pre_jacobian_name")
            : nullptr),
    _stress(this->template declareGenericProperty<RankTwoTensor, is_ad>(
        this->template getParam<MaterialPropertyName>("stress_name"))),
    _Jacobian_mult(this->isParamValid("jacobian_name")
                       ? &this->template declareGenericProperty<RankFourTensor, is_ad>(
                             this->template getParam<MaterialPropertyName>("jacobian_name"))
                       : nullptr)
{
}

template <bool is_ad>
void
VolumeDeformGradCorrectedStressTempl<is_ad>::initQpStatefulProperties()
{
  _stress[_qp] = _pre_stress[_qp];
}

template <bool is_ad>
void
VolumeDeformGradCorrectedStressTempl<is_ad>::computeQpProperties()
{
  computeQpStress();
}

template <bool is_ad>
void
VolumeDeformGradCorrectedStressTempl<is_ad>::computeQpStress()
{
  _stress[_qp] = _deformation_gradient[_qp] * _pre_stress[_qp] *
                 _deformation_gradient[_qp].transpose() / _deformation_gradient[_qp].det();

  if (_Jacobian_mult && _pre_Jacobian_mult)
    (*_Jacobian_mult)[_qp] = (*_pre_Jacobian_mult)[_qp];
}

template class VolumeDeformGradCorrectedStressTempl<false>;
template class VolumeDeformGradCorrectedStressTempl<true>;
