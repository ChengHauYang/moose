//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputeVolumetricDeformGrad.h"

registerMooseObject("SolidMechanicsApp", ComputeVolumetricDeformGrad);
registerMooseObject("SolidMechanicsApp", ADComputeVolumetricDeformGrad);

template <bool is_ad>
InputParameters
ComputeVolumetricDeformGradTempl<is_ad>::validParams()
{
  InputParameters params = Material::validParams();
  params.addClassDescription(
      "Computes volumetric deformation gradient and adjusts the total deformation gradient");
  params.addRequiredParam<MaterialPropertyName>(
      "pre_deform_grad_name", "Name of pre-adjusted deformation gradient variable");
  params.addRequiredParam<MaterialPropertyName>("volumetric_deform_grad_name",
                                                "Name of volumetric deformation gradient variable");
  params.addRequiredParam<MaterialPropertyName>("post_deform_grad_name",
                                                "Name of adjusted deformation gradient variable");
  return params;
}

template <bool is_ad>
ComputeVolumetricDeformGradTempl<is_ad>::ComputeVolumetricDeformGradTempl(
    const InputParameters & parameters)
  : DerivativeMaterialInterface<Material>(parameters),
    _pre_deform_grad(
        this->template getGenericMaterialProperty<RankTwoTensor, is_ad>("pre_deform_grad_name")),
    _volumetric_deform_grad(this->template declareGenericProperty<RankTwoTensor, is_ad>(
        this->template getParam<MaterialPropertyName>("volumetric_deform_grad_name"))),
    _post_deform_grad(this->template declareGenericProperty<RankTwoTensor, is_ad>(
        this->template getParam<MaterialPropertyName>("post_deform_grad_name")))
{
}

template <bool is_ad>
void
ComputeVolumetricDeformGradTempl<is_ad>::initQpStatefulProperties()
{
  _post_deform_grad[_qp].setToIdentity();
  _volumetric_deform_grad[_qp].setToIdentity();
}

template <bool is_ad>
void
ComputeVolumetricDeformGradTempl<is_ad>::computeQpProperties()
{
  createVolumetricDeformGrad();
  _post_deform_grad[_qp] = _volumetric_deform_grad[_qp].inverse() * _pre_deform_grad[_qp];
}

template <bool is_ad>
void
ComputeVolumetricDeformGradTempl<is_ad>::createVolumetricDeformGrad()
{
  _volumetric_deform_grad[_qp].setToIdentity();
}

template class ComputeVolumetricDeformGradTempl<false>;
template class ComputeVolumetricDeformGradTempl<true>;
