//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputeCosseratElasticityTensor.h"

registerMooseObject("SolidMechanicsApp", ComputeCosseratElasticityTensor);
registerMooseObject("SolidMechanicsApp", ADComputeCosseratElasticityTensor);

template <bool is_ad>
InputParameters
ComputeCosseratElasticityTensorTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addClassDescription("Compute Cosserat elasticity and flexural bending rigidity tensors");
  params.addRequiredParam<std::vector<Real>>("E_ijkl", "Elastic stiffness tensor for material");
  params.addParam<MooseEnum>(
      "fill_method", RankFourTensor::fillMethodEnum() = "symmetric9", "The fill method");
  params.addRequiredParam<std::vector<Real>>("B_ijkl", "Flexural bending rigidity tensor.");
  params.addParam<MooseEnum>("fill_method_bending",
                             RankFourTensor::fillMethodEnum() = "antisymmetric_isotropic",
                             "The fill method for the 'bending' tensor.");
  return params;
}

template <bool is_ad>
ComputeCosseratElasticityTensorTempl<is_ad>::ComputeCosseratElasticityTensorTempl(
    const InputParameters & parameters)
  : Base(parameters),
    _Eijkl(this->template getParam<std::vector<Real>>("E_ijkl"),
           (RankFourTensor::FillMethod)(int)this->template getParam<MooseEnum>("fill_method")),
    _Bijkl(
        this->template getParam<std::vector<Real>>("B_ijkl"),
        (RankFourTensor::FillMethod)(int)this->template getParam<MooseEnum>("fill_method_bending")),
    _elastic_flexural_rigidity_tensor(this->template declareGenericProperty<RankFourTensor, is_ad>(
        "elastic_flexural_rigidity_tensor"))
{
  if (!this->isParamValid("elasticity_tensor_prefactor"))
    this->issueGuarantee(_elasticity_tensor_name, Guarantee::CONSTANT_IN_TIME);
}

template <bool is_ad>
void
ComputeCosseratElasticityTensorTempl<is_ad>::computeQpElasticityTensor()
{
  _elasticity_tensor[_qp] = _Eijkl;
  _elastic_flexural_rigidity_tensor[_qp] = _Bijkl;
}

template class ComputeCosseratElasticityTensorTempl<false>;
template class ComputeCosseratElasticityTensorTempl<true>;
