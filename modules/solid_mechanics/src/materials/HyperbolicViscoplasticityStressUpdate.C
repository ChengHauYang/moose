//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HyperbolicViscoplasticityStressUpdate.h"

#include "Function.h"
#include "ElasticityTensorTools.h"

registerMooseObject("SolidMechanicsApp", HyperbolicViscoplasticityStressUpdate);
registerMooseObject("SolidMechanicsApp", ADHyperbolicViscoplasticityStressUpdate);

template <bool is_ad>
InputParameters
HyperbolicViscoplasticityStressUpdateTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addClassDescription("This class uses the discrete material for a hyperbolic sine "
                             "viscoplasticity model in which the effective plastic strain is "
                             "solved for using a creep approach.");

  // Linear strain hardening parameters
  params.addRequiredParam<Real>("yield_stress",
                                "The point at which plastic strain begins accumulating");
  params.addRequiredParam<Real>("hardening_constant", "Hardening slope");

  // Viscoplasticity constitutive equation parameters
  params.addRequiredParam<Real>("c_alpha",
                                "Viscoplasticity coefficient, scales the hyperbolic function");
  params.addRequiredParam<Real>("c_beta",
                                "Viscoplasticity coefficient inside the hyperbolic sin function");
  params.addDeprecatedParam<std::string>(
      "plastic_prepend",
      "",
      "String that is prepended to the plastic_strain Material Property",
      "This has been replaced by the 'base_name' parameter");
  params.set<std::string>("effective_inelastic_strain_name") = "effective_plastic_strain";

  return params;
}

template <bool is_ad>
HyperbolicViscoplasticityStressUpdateTempl<is_ad>::HyperbolicViscoplasticityStressUpdateTempl(
    const InputParameters & parameters)
  : Base(parameters),
    _plastic_prepend(this->template getParam<std::string>("plastic_prepend")),
    _yield_stress(parameters.get<Real>("yield_stress")),
    _hardening_constant(parameters.get<Real>("hardening_constant")),
    _c_alpha(parameters.get<Real>("c_alpha")),
    _c_beta(parameters.get<Real>("c_beta")),
    _yield_condition(-1.0), // set to a non-physical value to catch uninitalized yield condition
    _hardening_variable(this->template declareGenericProperty<Real, is_ad>("hardening_variable")),
    _hardening_variable_old(this->template getMaterialPropertyOld<Real>("hardening_variable")),

    _plastic_strain(this->template declareGenericProperty<RankTwoTensor, is_ad>(
        _base_name + _plastic_prepend + "plastic_strain")),
    _plastic_strain_old(this->template getMaterialPropertyOld<RankTwoTensor>(
        _base_name + _plastic_prepend + "plastic_strain"))
{
}

template <bool is_ad>
void
HyperbolicViscoplasticityStressUpdateTempl<is_ad>::initQpStatefulProperties()
{
  _hardening_variable[_qp] = 0.0;
  _plastic_strain[_qp].zero();
}

template <bool is_ad>
void
HyperbolicViscoplasticityStressUpdateTempl<is_ad>::propagateQpStatefulProperties()
{
  _hardening_variable[_qp] = _hardening_variable_old[_qp];
  _plastic_strain[_qp] = _plastic_strain_old[_qp];

  this->propagateQpStatefulPropertiesRadialReturn();
}

template <bool is_ad>
void
HyperbolicViscoplasticityStressUpdateTempl<is_ad>::computeStressInitialize(
    const GenericReal<is_ad> & effective_trial_stress,
    const GenericRankFourTensor<is_ad> & elasticity_tensor)
{
  Base::computeStressInitialize(effective_trial_stress, elasticity_tensor);

  _yield_condition = effective_trial_stress - _hardening_variable_old[_qp] - _yield_stress;

  _hardening_variable[_qp] = _hardening_variable_old[_qp];
  _plastic_strain[_qp] = _plastic_strain_old[_qp];
}

template <bool is_ad>
GenericReal<is_ad>
HyperbolicViscoplasticityStressUpdateTempl<is_ad>::computeResidual(
    const GenericReal<is_ad> & effective_trial_stress, const GenericReal<is_ad> & scalar)
{
  using std::cosh, std::sinh;
  GenericReal<is_ad> residual = 0.0;

  mooseAssert(_yield_condition != -1.0,
              "the yield stress was not updated by computeStressInitialize");

  if (_yield_condition > 0.0)
  {
    const GenericReal<is_ad> xflow =
        _c_beta * (effective_trial_stress - (_three_shear_modulus * scalar) -
                   computeHardeningValue(scalar) - _yield_stress);
    const GenericReal<is_ad> xphi = _c_alpha * sinh(xflow);

    _xphidp = -_three_shear_modulus * _c_alpha * _c_beta * cosh(xflow);
    _xphir = -_c_alpha * _c_beta * cosh(xflow);
    residual = xphi * _dt - scalar;
  }
  return residual;
}

template <bool is_ad>
GenericReal<is_ad>
HyperbolicViscoplasticityStressUpdateTempl<is_ad>::computeDerivative(
    const GenericReal<is_ad> & /*effective_trial_stress*/, const GenericReal<is_ad> & /*scalar*/)
{
  GenericReal<is_ad> derivative = 1.0;
  if (_yield_condition > 0.0)
    derivative = _xphidp * _dt + _hardening_constant * _xphir * _dt - 1.0;

  return derivative;
}

template <bool is_ad>
void
HyperbolicViscoplasticityStressUpdateTempl<is_ad>::iterationFinalize(
    const GenericReal<is_ad> & scalar)
{
  if (_yield_condition > 0.0)
    _hardening_variable[_qp] = computeHardeningValue(scalar);
}

template <bool is_ad>
GenericReal<is_ad>
HyperbolicViscoplasticityStressUpdateTempl<is_ad>::computeHardeningValue(GenericReal<is_ad> scalar)
{
  return _hardening_variable_old[_qp] + (_hardening_constant * scalar);
}

template <bool is_ad>
void
HyperbolicViscoplasticityStressUpdateTempl<is_ad>::computeStressFinalize(
    const GenericRankTwoTensor<is_ad> & plasticStrainIncrement)
{
  _plastic_strain[_qp] += plasticStrainIncrement;
}

template class HyperbolicViscoplasticityStressUpdateTempl<false>;
template class HyperbolicViscoplasticityStressUpdateTempl<true>;
