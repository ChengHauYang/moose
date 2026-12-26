//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputeCrystalPlasticityEigenstrainBase.h"
#include "RankTwoTensor.h"

template <bool is_ad>
InputParameters
ComputeCrystalPlasticityEigenstrainBaseTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();

  // The return stress increment classes are intended to be iterative materials, so must set compute
  // = false for all inheriting classes
  params.set<bool>("compute") = false;
  params.suppressParameter<bool>("compute");

  params.addRequiredParam<std::string>(
      "deformation_gradient_name",
      "Material property name for the deformation gradient tensor computed "
      "by this model.");
  return params;
}

template <bool is_ad>
ComputeCrystalPlasticityEigenstrainBaseTempl<is_ad>::ComputeCrystalPlasticityEigenstrainBaseTempl(
    const InputParameters & parameters)
  : Base(parameters),
    _deformation_gradient_name(_base_name +
                               this->template getParam<std::string>("deformation_gradient_name")),
    _deformation_gradient(
        this->template declareGenericProperty<RankTwoTensor, is_ad>(_deformation_gradient_name)),
    _deformation_gradient_old(
        this->template getMaterialPropertyOld<RankTwoTensor>(_deformation_gradient_name)),
    _crysrot(this->template getMaterialProperty<RankTwoTensor>(
        "crysrot")) // defined in the elasticity tensor classes for crystal plasticity
{
}

template <bool is_ad>
void
ComputeCrystalPlasticityEigenstrainBaseTempl<is_ad>::initQpStatefulProperties()
{
  Base::initQpStatefulProperties();

  // Initialize deformation gradient to be identity
  _deformation_gradient[_qp].zero();
  _deformation_gradient[_qp].addIa(1.0);
}

template <bool is_ad>
void
ComputeCrystalPlasticityEigenstrainBaseTempl<is_ad>::computeQpEigenstrain()
{
  // updates the deformation gradient from the child class
  computeQpDeformationGradient();
  // use the updated deformation gradient for the eigenstrain calculation
  _eigenstrain[_qp] = 0.5 * (_deformation_gradient[_qp].transpose() * _deformation_gradient[_qp] -
                             RankTwoTensor::Identity());
}

template <bool is_ad>
void
ComputeCrystalPlasticityEigenstrainBaseTempl<is_ad>::setQp(const unsigned int & qp)
{
  _qp = qp;
}

template <bool is_ad>
void
ComputeCrystalPlasticityEigenstrainBaseTempl<is_ad>::setSubstepDt(const Real & substep_dt)
{
  _substep_dt = substep_dt;
}

template <bool is_ad>
const GenericRankTwoTensor<is_ad>
ComputeCrystalPlasticityEigenstrainBaseTempl<is_ad>::getDeformationGradient() const
{
  return _deformation_gradient[_qp];
}

template <bool is_ad>
const GenericRankTwoTensor<is_ad>
ComputeCrystalPlasticityEigenstrainBaseTempl<is_ad>::getDeformationGradientInverse() const
{
  return _deformation_gradient[_qp].inverse();
}

template class ComputeCrystalPlasticityEigenstrainBaseTempl<false>;
template class ComputeCrystalPlasticityEigenstrainBaseTempl<true>;
