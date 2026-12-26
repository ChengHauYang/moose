//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputeDeformGradBasedStress.h"

registerMooseObject("SolidMechanicsApp", ComputeDeformGradBasedStress);
registerMooseObject("SolidMechanicsApp", ADComputeDeformGradBasedStress);

template <bool is_ad>
InputParameters
ComputeDeformGradBasedStressTempl<is_ad>::validParams()
{
  InputParameters params = Material::validParams();
  params.addClassDescription("Computes stress based on Lagrangian strain");
  params.addRequiredParam<MaterialPropertyName>("deform_grad_name",
                                                "Name of deformation gradient variable");
  params.addRequiredParam<MaterialPropertyName>("elasticity_tensor_name",
                                                "Name of elasticity tensor variable");
  params.addRequiredParam<MaterialPropertyName>("stress_name", "Name of stress variable");
  params.addRequiredParam<MaterialPropertyName>("jacobian_name", "Name of Jacobian variable");
  return params;
}

template <bool is_ad>
ComputeDeformGradBasedStressTempl<is_ad>::ComputeDeformGradBasedStressTempl(
    const InputParameters & parameters)
  : DerivativeMaterialInterface<Material>(parameters),
    _deformation_gradient(
        this->template getGenericMaterialProperty<RankTwoTensor, is_ad>("deform_grad_name")),
    _elasticity_tensor(
        this->template getGenericMaterialProperty<RankFourTensor, is_ad>("elasticity_tensor_name")),
    _stress(this->template declareGenericProperty<RankTwoTensor, is_ad>(
        this->template getParam<MaterialPropertyName>("stress_name"))),
    _Jacobian_mult(this->template declareGenericProperty<RankFourTensor, is_ad>(
        this->template getParam<MaterialPropertyName>("jacobian_name")))
{
}

template <bool is_ad>
void
ComputeDeformGradBasedStressTempl<is_ad>::initQpStatefulProperties()
{
  _stress[_qp].zero();
}

template <bool is_ad>
void
ComputeDeformGradBasedStressTempl<is_ad>::computeQpProperties()
{
  computeQpStress();
}

template <bool is_ad>
void
ComputeDeformGradBasedStressTempl<is_ad>::computeQpStress()
{
  const RankTwoTensor iden(RankTwoTensor::initIdentity);
  const auto ee =
      0.5 * (_deformation_gradient[_qp].transpose() * _deformation_gradient[_qp] - iden);
  const auto pk2 = _elasticity_tensor[_qp] * ee;

  _stress[_qp] = _deformation_gradient[_qp] * pk2 * _deformation_gradient[_qp].transpose() /
                 _deformation_gradient[_qp].det();
  _Jacobian_mult[_qp] = _elasticity_tensor[_qp];
}

template class ComputeDeformGradBasedStressTempl<false>;
template class ComputeDeformGradBasedStressTempl<true>;
