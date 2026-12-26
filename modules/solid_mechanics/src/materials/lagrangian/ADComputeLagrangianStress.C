//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ADComputeLagrangianStress.h"
#include "ComputeLagrangianObjectiveStress.h"
#include "LagrangianRotation.h"
#include "SymmetricRankTwoTensor.h"

InputParameters
ADComputeLagrangianStressBase::validParams()
{
  return ComputeLagrangianStressBase::validParams();
}

ADComputeLagrangianStressBase::ADComputeLagrangianStressBase(const InputParameters & parameters)
  : Material(parameters),
    GuaranteeConsumer(this),
    _base_name(isParamValid("base_name") ? getParam<std::string>("base_name") + "_" : ""),
    _large_kinematics(false),
    _F(getADMaterialPropertyByName<RankTwoTensor>(_base_name + "deformation_gradient")),
    _F_ust(getADMaterialPropertyByName<RankTwoTensor>(_base_name +
                                                      "unstabilized_deformation_gradient")),
    _cauchy_stress(declareADProperty<RankTwoTensor>(_base_name + "cauchy_stress")),
    _pk1_stress(declareADProperty<RankTwoTensor>(_base_name + "pk1_stress"))
{
}

void
ADComputeLagrangianStressBase::initialSetup()
{
  Material::initialSetup();
  _large_kinematics = hasGuaranteedMaterialProperty(_base_name + "deformation_gradient",
                                                    Guarantee::LARGE_KINEMATICS);
  if (isParamSetByUser("large_kinematics") &&
      getParam<bool>("large_kinematics") != _large_kinematics)
    paramError("large_kinematics", "The kinematics must match the strain calculator.");
}

void
ADComputeLagrangianStressBase::initQpStatefulProperties()
{
  _cauchy_stress[_qp].zero();
  _pk1_stress[_qp].zero();
}

void
ADComputeLagrangianStressBase::computeQpProperties()
{
  const auto & F = _F_ust[_qp];
  _cauchy_stress[_qp] = computeCauchyStress();
  _pk1_stress[_qp] = _large_kinematics ? F.det() * _cauchy_stress[_qp] * F.inverse().transpose()
                                       : _cauchy_stress[_qp];
}

ADComputeLagrangianStressPK2::ADComputeLagrangianStressPK2(const InputParameters & parameters)
  : ADComputeLagrangianStressBase(parameters),
    _E(declareADProperty<RankTwoTensor>(_base_name + "green_lagrange_strain")),
    _pk2(declareADProperty<RankTwoTensor>(_base_name + "pk2_stress"))
{
}

ADRankTwoTensor
ADComputeLagrangianStressPK2::computeCauchyStress()
{
  const auto & F = _F[_qp];
  const auto I = ADRankTwoTensor::Identity();
  _E[_qp] = 0.5 * (F.transpose() * F - I);
  _pk2[_qp] = computePK2Stress(_large_kinematics ? _E[_qp] : 0.5 * (F + F.transpose()) - I);
  return _large_kinematics ? F * _pk2[_qp] * F.transpose() / F.det() : _pk2[_qp];
}

InputParameters
ADComputeLagrangianObjectiveStress::validParams()
{
  return ComputeLagrangianObjectiveStress::validParams();
}

ADComputeLagrangianObjectiveStress::ADComputeLagrangianObjectiveStress(
    const InputParameters & parameters)
  : ADComputeLagrangianStressBase(parameters),
    _small_stress(declareADProperty<RankTwoTensor>(_base_name + "small_stress")),
    _small_old(getMaterialPropertyOld<RankTwoTensor>(_base_name + "small_stress")),
    _cauchy_old(getMaterialPropertyOld<RankTwoTensor>(_base_name + "cauchy_stress")),
    _dL(getADMaterialPropertyByName<RankTwoTensor>(_base_name +
                                                   "spatial_deformation_gradient_increment")),
    _dw(getADMaterialPropertyByName<RankTwoTensor>(_base_name + "vorticity_increment")),
    _inv_df(getADMaterialPropertyByName<RankTwoTensor>(_base_name +
                                                       "inverse_incremental_deformation_gradient")),
    _rate(getParam<MooseEnum>("objective_rate")),
    _passthrough(getParam<bool>("rotate_old_stress")),
    _rotation(_rate == "green_naghdi"
                  ? &getADMaterialPropertyByName<RankTwoTensor>(_base_name + "rotation")
                  : nullptr),
    _rotation_old(_rotation ? &getMaterialPropertyOldByName<RankTwoTensor>(_base_name + "rotation")
                            : nullptr)
{
}

void
ADComputeLagrangianObjectiveStress::initQpStatefulProperties()
{
  ADComputeLagrangianStressBase::initQpStatefulProperties();
  _small_stress[_qp].zero();
}

ADRankTwoTensor
ADComputeLagrangianObjectiveStress::computeCauchyStress()
{
  _small_stress[_qp] = computeSmallStress();
  if (!_large_kinematics || _passthrough)
    return _small_stress[_qp];
  const auto trial = _cauchy_old[_qp] + (_small_stress[_qp] - _small_old[_qp]);
  if (_rate == "rashid")
  {
    const auto R = LagrangianKinematics::rotationIncrement(_inv_df[_qp], _dw[_qp], false);
    return R * trial * R.transpose();
  }
  auto Q = _rate == "truesdell" ? _dL[_qp] : _dw[_qp];
  if (_rotation)
    Q = ((*_rotation)[_qp] * (*_rotation_old)[_qp].transpose() - ADRankTwoTensor::Identity()) *
        _inv_df[_qp];

  // Differentiate A(Q) sigma = trial implicitly. A single real factorization applies
  // to all derivative directions, including the derivative of the advection operator.
  const RankTwoTensor q = MetaPhysicL::raw_value(Q);
  const auto I = RankTwoTensor::Identity();
  usingTensorIndices(i, j, k, l);
  const auto inv =
      ((1.0 + q.trace()) * I.times<i, k, j, l>(I) - q.times<i, k, j, l>(I) - I.times<i, k, j, l>(q))
          .inverse();
  const RankTwoTensor sigma = inv * MetaPhysicL::raw_value(trial);
  const auto dq = Q - q;
  return inv * (trial - dq.trace() * sigma + dq * sigma + sigma * dq.transpose());
}

registerMooseObject("SolidMechanicsApp", ADComputeStVenantKirchhoffStress);

InputParameters
ADComputeStVenantKirchhoffStress::validParams()
{
  auto params = ADComputeLagrangianStressPK2::validParams();
  params.addClassDescription("Compute AD St. Venant-Kirchhoff stress.");
  params.addParam<MaterialPropertyName>(
      "elasticity_tensor", "elasticity_tensor", "AD property for elasticity tensor.");
  return params;
}

ADComputeStVenantKirchhoffStress::ADComputeStVenantKirchhoffStress(
    const InputParameters & parameters)
  : ADComputeLagrangianStressPK2(parameters),
    _C(getADMaterialPropertyByName<RankFourTensor>(
        _base_name + getParam<MaterialPropertyName>("elasticity_tensor")))
{
}

void
ADComputeStVenantKirchhoffStress::initialSetup()
{
  ADComputeLagrangianStressPK2::initialSetup();
  if (!hasGuaranteedMaterialProperty(
          _base_name + getParam<MaterialPropertyName>("elasticity_tensor"), Guarantee::ISOTROPIC))
    paramError("elasticity_tensor", "An isotropic elasticity tensor is required.");
}

ADRankTwoTensor
ADComputeStVenantKirchhoffStress::computePK2Stress(const ADRankTwoTensor & strain)
{
  return _C[_qp] * strain;
}

registerMooseObject("SolidMechanicsApp", ADComputeNeoHookeanStress);

InputParameters
ADComputeNeoHookeanStress::validParams()
{
  auto params = ADComputeLagrangianStressPK2::validParams();
  params.addClassDescription("Compute AD compressible neo-Hookean stress.");
  params.addParam<MaterialPropertyName>("lambda", "lambda", "AD property for lambda.");
  params.addParam<MaterialPropertyName>("mu", "mu", "AD property for mu.");
  return params;
}

ADComputeNeoHookeanStress::ADComputeNeoHookeanStress(const InputParameters & parameters)
  : ADComputeLagrangianStressPK2(parameters),
    _lambda(getADMaterialProperty<Real>(getParam<MaterialPropertyName>("lambda"))),
    _mu(getADMaterialProperty<Real>(getParam<MaterialPropertyName>("mu")))
{
}

ADRankTwoTensor
ADComputeNeoHookeanStress::computePK2Stress(const ADRankTwoTensor & strain)
{
  using std::log;
  const auto I = ADRankTwoTensor::Identity();
  if (_large_kinematics)
    return (_lambda[_qp] * log(_F[_qp].det()) - _mu[_qp]) * (2 * strain + I).inverse() +
           _mu[_qp] * I;
  return _lambda[_qp] * strain.trace() * I + 2 * _mu[_qp] * strain;
}

registerMooseObject("SolidMechanicsApp", ADComputeLagrangianLinearElasticStress);

InputParameters
ADComputeLagrangianLinearElasticStress::validParams()
{
  auto params = ADComputeLagrangianObjectiveStress::validParams();
  params.addClassDescription("Compute the AD objective response of a linear elastic material.");
  params.addParam<MaterialPropertyName>(
      "elasticity_tensor", "elasticity_tensor", "AD property for elasticity tensor.");
  return params;
}

ADComputeLagrangianLinearElasticStress::ADComputeLagrangianLinearElasticStress(
    const InputParameters & parameters)
  : ADComputeLagrangianObjectiveStress(parameters),
    _C(getADMaterialPropertyByName<RankFourTensor>(
        _base_name + getParam<MaterialPropertyName>("elasticity_tensor"))),
    _strain(getADMaterialPropertyByName<RankTwoTensor>(_base_name + "mechanical_strain"))
{
}

ADRankTwoTensor
ADComputeLagrangianLinearElasticStress::computeSmallStress()
{
  return _C[_qp] * _strain[_qp];
}

registerMooseObject("SolidMechanicsApp", ADComputeHypoelasticStVenantKirchhoffStress);

InputParameters
ADComputeHypoelasticStVenantKirchhoffStress::validParams()
{
  auto params = ADComputeLagrangianObjectiveStress::validParams();
  params.addClassDescription("Compute the AD hypoelastic St. Venant-Kirchhoff response.");
  params.addParam<MaterialPropertyName>(
      "elasticity_tensor", "elasticity_tensor", "AD property for elasticity tensor.");
  return params;
}

ADComputeHypoelasticStVenantKirchhoffStress::ADComputeHypoelasticStVenantKirchhoffStress(
    const InputParameters & parameters)
  : ADComputeLagrangianObjectiveStress(parameters),
    _C(getADMaterialPropertyByName<RankFourTensor>(
        _base_name + getParam<MaterialPropertyName>("elasticity_tensor"))),
    _increment(getADMaterialPropertyByName<RankTwoTensor>(_base_name + "strain_increment"))
{
}

ADRankTwoTensor
ADComputeHypoelasticStVenantKirchhoffStress::computeSmallStress()
{
  const auto dL = _increment[_qp] + _dw[_qp];
  if (!_large_kinematics)
    return _small_old[_qp] + _C[_qp] * dL;
  const auto & F = _F[_qp];
  return _small_old[_qp] + F * (_C[_qp] * (F.transpose() * dL * F)) * F.transpose() / F.det();
}

registerMooseObject("SolidMechanicsApp", ADComputeLagrangianCauchyCustomStress);

InputParameters
ADComputeLagrangianCauchyCustomStress::validParams()
{
  auto params = ADComputeLagrangianStressBase::validParams();
  params.addClassDescription(
      "Transform the supplied AD custom cauchy stress for Lagrangian force balance.");
  params.addRequiredParam<MaterialPropertyName>("custom_cauchy_stress",
                                                "AD property for custom cauchy stress.");
  return params;
}

ADComputeLagrangianCauchyCustomStress::ADComputeLagrangianCauchyCustomStress(
    const InputParameters & parameters)
  : ADComputeLagrangianStressBase(parameters),
    _input(getADMaterialProperty<RankTwoTensor>("custom_cauchy_stress"))
{
}

ADRankTwoTensor
ADComputeLagrangianCauchyCustomStress::computeCauchyStress()
{
  return ADRankTwoTensor(_input[_qp]);
}

registerMooseObject("SolidMechanicsApp", ADComputeLagrangianObjectiveCustomStress);

InputParameters
ADComputeLagrangianObjectiveCustomStress::validParams()
{
  auto params = ADComputeLagrangianObjectiveStress::validParams();
  params.addClassDescription(
      "Transform the supplied AD custom small stress for Lagrangian force balance.");
  params.addRequiredParam<MaterialPropertyName>("custom_small_stress",
                                                "AD property for custom small stress.");
  return params;
}

ADComputeLagrangianObjectiveCustomStress::ADComputeLagrangianObjectiveCustomStress(
    const InputParameters & parameters)
  : ADComputeLagrangianObjectiveStress(parameters),
    _input(getADMaterialProperty<RankTwoTensor>("custom_small_stress"))
{
}

ADRankTwoTensor
ADComputeLagrangianObjectiveCustomStress::computeSmallStress()
{
  return ADRankTwoTensor(_input[_qp]);
}

registerMooseObject("SolidMechanicsApp", ADComputeLagrangianObjectiveCustomSymmetricStress);

InputParameters
ADComputeLagrangianObjectiveCustomSymmetricStress::validParams()
{
  auto params = ADComputeLagrangianObjectiveStress::validParams();
  params.addClassDescription(
      "Transform the supplied AD custom small stress for Lagrangian force balance.");
  params.addRequiredParam<MaterialPropertyName>("custom_small_stress",
                                                "AD property for custom small stress.");
  return params;
}

ADComputeLagrangianObjectiveCustomSymmetricStress::
    ADComputeLagrangianObjectiveCustomSymmetricStress(const InputParameters & parameters)
  : ADComputeLagrangianObjectiveStress(parameters),
    _input(getADMaterialProperty<SymmetricRankTwoTensor>("custom_small_stress"))
{
}

ADRankTwoTensor
ADComputeLagrangianObjectiveCustomSymmetricStress::computeSmallStress()
{
  return ADRankTwoTensor(_input[_qp]);
}

registerMooseObject("SolidMechanicsApp", ADComputeLagrangianStressCustomPK2);

InputParameters
ADComputeLagrangianStressCustomPK2::validParams()
{
  auto params = ADComputeLagrangianStressPK2::validParams();
  params.addClassDescription(
      "Transform the supplied AD custom pk2 stress for Lagrangian force balance.");
  params.addRequiredParam<MaterialPropertyName>("custom_pk2_stress",
                                                "AD property for custom pk2 stress.");
  return params;
}

ADComputeLagrangianStressCustomPK2::ADComputeLagrangianStressCustomPK2(
    const InputParameters & parameters)
  : ADComputeLagrangianStressPK2(parameters),
    _input(getADMaterialProperty<RankTwoTensor>("custom_pk2_stress"))
{
}

void
ADComputeLagrangianStressCustomPK2::initialSetup()
{
  ADComputeLagrangianStressPK2::initialSetup();
  if (!_large_kinematics)
    mooseError("Custom PK2 stress requires large kinematics.");
}

ADRankTwoTensor
ADComputeLagrangianStressCustomPK2::computePK2Stress(const ADRankTwoTensor &)
{
  return ADRankTwoTensor(_input[_qp]);
}

registerMooseObject("SolidMechanicsApp", ADComputeLagrangianWrappedStress);

InputParameters
ADComputeLagrangianWrappedStress::validParams()
{
  auto params = ADComputeLagrangianObjectiveStress::validParams();
  params.addClassDescription(
      "Transform the supplied AD input stress for Lagrangian force balance.");
  params.addParam<MaterialPropertyName>("input_stress", "stress", "AD property for input stress.");
  return params;
}

ADComputeLagrangianWrappedStress::ADComputeLagrangianWrappedStress(
    const InputParameters & parameters)
  : ADComputeLagrangianObjectiveStress(parameters),
    _input(getADMaterialPropertyByName<RankTwoTensor>(
        _base_name + getParam<MaterialPropertyName>("input_stress")))
{
}

ADRankTwoTensor
ADComputeLagrangianWrappedStress::computeSmallStress()
{
  return ADRankTwoTensor(_input[_qp]);
}
