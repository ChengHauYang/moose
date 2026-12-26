//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ADComputeSimoHughesJ2PlasticityStress.h"
registerMooseObject("SolidMechanicsApp", ADComputeSimoHughesJ2PlasticityStress);

InputParameters
ADComputeSimoHughesJ2PlasticityStress::validParams()
{
  InputParameters params =
      DerivativeMaterialInterface<ADComputeLagrangianStressBase>::validParams();
  params += ADSingleVariableReturnMappingSolution::validParams();
  params.addClassDescription("The Simo-Hughes style J2 plasticity.");
  params.addParam<MaterialPropertyName>(
      "elasticity_tensor", "elasticity_tensor", "The name of the elasticity tensor.");
  params.addRequiredParam<MaterialName>("flow_stress_material",
                                        "The material defining the flow stress");
  return params;
}

ADComputeSimoHughesJ2PlasticityStress::ADComputeSimoHughesJ2PlasticityStress(
    const InputParameters & parameters)
  : DerivativeMaterialInterface<ADComputeLagrangianStressBase>(parameters),
    ADSingleVariableReturnMappingSolution(parameters),
    _elasticity_tensor_name(_base_name + getParam<MaterialPropertyName>("elasticity_tensor")),
    _elasticity_tensor(getADMaterialProperty<RankFourTensor>(_elasticity_tensor_name)),
    _F_old(getMaterialPropertyOld<RankTwoTensor>(_base_name + "deformation_gradient")),
    _ep_name(_base_name + "effective_plastic_strain"),
    _ep(declareADProperty<Real>(_ep_name)),
    _ep_old(getMaterialPropertyOldByName<Real>(_ep_name)),
    _be(declareADProperty<RankTwoTensor>(_base_name +
                                         "volume_preserving_elastic_left_cauchy_green_strain")),
    _be_old(getMaterialPropertyOldByName<RankTwoTensor>(
        _base_name + "volume_preserving_elastic_left_cauchy_green_strain")),
    _Np(declareADProperty<RankTwoTensor>(_base_name + "flow_direction")),
    _flow_stress_material(nullptr),
    _flow_stress_name(_base_name + "flow_stress"),
    _H(getADMaterialPropertyByName<Real>(_flow_stress_name)),
    _dH(getDefaultMaterialPropertyByName<Real, true>(
        derivativePropertyName(_flow_stress_name, {_ep_name}))),
    _inv_df(getADMaterialPropertyByName<RankTwoTensor>(_base_name +
                                                       "inverse_incremental_deformation_gradient"))
{
}

void
ADComputeSimoHughesJ2PlasticityStress::initialSetup()
{
  ADComputeLagrangianStressBase::initialSetup();

  // The elastic predictor uses the incremental deformation gradient, which is the identity with
  // small kinematics, so the model would have no deviatoric response.
  if (!_large_kinematics)
    mooseError("ADComputeSimoHughesJ2PlasticityStress requires large kinematics; set "
               "large_kinematics = true on the ComputeLagrangianStrain calculator.");

  _flow_stress_material = &getMaterial("flow_stress_material");

  // Enforce isotropic elastic tensor
  if (!hasGuaranteedMaterialProperty(_elasticity_tensor_name, Guarantee::ISOTROPIC))
    mooseError("ADComputeSimoHughesJ2PlasticityStress requires an isotropic elasticity tensor");
}

void
ADComputeSimoHughesJ2PlasticityStress::initQpStatefulProperties()
{
  ADComputeLagrangianStressBase::initQpStatefulProperties();
  _be[_qp].setToIdentity();
  _ep[_qp] = 0;
}

ADRankTwoTensor
ADComputeSimoHughesJ2PlasticityStress::computeCauchyStress()
{
  using std::pow, std::sqrt;

  const auto G = ElasticityTensorTools::getIsotropicShearModulus(_elasticity_tensor[_qp]);
  const auto K = ElasticityTensorTools::getIsotropicBulkModulus(_elasticity_tensor[_qp]);
  const auto f = _inv_df[_qp].inverse();
  const auto f_bar = f / pow(f.det(), 1.0 / 3.0);
  _be[_qp] = f_bar * _be_old[_qp] * f_bar.transpose();
  const ADRankTwoTensor s = G * _be[_qp].deviatoric();
  const auto norm_sq = s.doubleContraction(s);
  if (norm_sq > 0)
    _Np[_qp] = sqrt(1.5) * s / sqrt(norm_sq);
  else
    _Np[_qp].zero();
  const auto effective = s.doubleContraction(_Np[_qp]);
  ADReal plastic_increment = 0;
  if (computeResidual(effective, 0) > 0)
    returnMappingSolve(effective, plastic_increment, _console);

  _ep[_qp] = _ep_old[_qp] + plastic_increment;
  _be[_qp] -= 2.0 / 3.0 * plastic_increment * _be[_qp].trace() * _Np[_qp];
  const auto J = _F[_qp].det();
  return (K * (J * J - 1) / 2 * ADRankTwoTensor::Identity() + G * _be[_qp].deviatoric()) / J;
}

Real
ADComputeSimoHughesJ2PlasticityStress::computeReferenceResidual(
    const ADReal & effective_trial_stress, const ADReal & scalar)
{
  const auto G = ElasticityTensorTools::getIsotropicShearModulus(_elasticity_tensor[_qp]);
  return MetaPhysicL::raw_value(effective_trial_stress - G * scalar * _be[_qp].trace());
}

ADReal
ADComputeSimoHughesJ2PlasticityStress::computeResidual(const ADReal & effective_trial_stress,
                                                       const ADReal & scalar)
{
  const auto G = ElasticityTensorTools::getIsotropicShearModulus(_elasticity_tensor[_qp]);

  // Update the flow stress
  _ep[_qp] = _ep_old[_qp] + scalar;
  _flow_stress_material->computePropertiesAtQp(_qp);

  return effective_trial_stress - G * scalar * _be[_qp].trace() - _H[_qp];
}

ADReal
ADComputeSimoHughesJ2PlasticityStress::computeDerivative(const ADReal & /*effective_trial_stress*/,
                                                         const ADReal & scalar)
{
  const auto G = ElasticityTensorTools::getIsotropicShearModulus(_elasticity_tensor[_qp]);

  // Update the flow stress
  _ep[_qp] = _ep_old[_qp] + scalar;
  _flow_stress_material->computePropertiesAtQp(_qp);

  return -G * _be[_qp].trace() - _dH[_qp];
}
