//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "PlasticTruss.h"
#include "Function.h"
#include "MooseException.h"
#include "MathUtils.h"

registerMooseObject("SolidMechanicsApp", PlasticTruss);
registerMooseObject("SolidMechanicsApp", ADPlasticTruss);

template <bool is_ad>
InputParameters
PlasticTrussTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addClassDescription(
      "Computes the stress and strain for a truss element with plastic behavior defined by either "
      "linear hardening or a user-defined hardening function.");
  params.addRequiredParam<Real>("yield_stress",
                                "Yield stress after which plastic strain starts accumulating");
  params.addParam<Real>("hardening_constant", 0.0, "Hardening slope");
  params.addParam<FunctionName>("hardening_function",
                                "Engineering stress as a function of plastic strain");
  params.addParam<Real>(
      "absolute_tolerance", 1e-10, "Absolute convergence tolerance for Newton iteration");
  params.addParam<Real>(
      "relative_tolerance", 1e-8, "Relative convergence tolerance for Newton iteration");
  return params;
}

template <bool is_ad>
PlasticTrussTempl<is_ad>::PlasticTrussTempl(const InputParameters & parameters)
  : Base(parameters),
    _yield_stress(this->template getParam<Real>("yield_stress")), // Read from input file
    _hardening_constant(this->template getParam<Real>("hardening_constant")),
    _hardening_function(
        this->isParamValid("hardening_function") ? &this->getFunction("hardening_function") : NULL),
    _absolute_tolerance(parameters.get<Real>("absolute_tolerance")),
    _relative_tolerance(parameters.get<Real>("relative_tolerance")),
    _total_stretch_old(this->template getMaterialPropertyOld<Real>(_base_name + "total_stretch")),
    _plastic_strain(
        this->template declareGenericProperty<Real, is_ad>(_base_name + "plastic_stretch")),
    _plastic_strain_old(
        this->template getMaterialPropertyOld<Real>(_base_name + "plastic_stretch")),
    _stress_old(this->template getMaterialPropertyOld<Real>(_base_name + "axial_stress")),
    _hardening_variable(
        this->template declareGenericProperty<Real, is_ad>(_base_name + "hardening_variable")),
    _hardening_variable_old(
        this->template getMaterialPropertyOld<Real>(_base_name + "hardening_variable")),
    _max_its(1000)
{
  if (!parameters.isParamSetByUser("hardening_constant") &&
      !this->isParamValid("hardening_function"))
    mooseError("PlasticTruss: Either hardening_constant or hardening_function must be defined");

  if (parameters.isParamSetByUser("hardening_constant") && this->isParamValid("hardening_function"))
    mooseError("PlasticTruss: Only the hardening_constant or only the hardening_function can be "
               "defined but not both");
}

template <bool is_ad>
void
PlasticTrussTempl<is_ad>::initQpStatefulProperties()
{
  TrussMaterialTempl<is_ad>::initQpStatefulProperties();
  _plastic_strain[_qp] = 0.0;
  _hardening_variable[_qp] = 0.0;
}

template <bool is_ad>
void
PlasticTrussTempl<is_ad>::computeQpStrain()
{
  _total_stretch[_qp] = _current_length / _origin_length - 1.0;
}

template <bool is_ad>
void
PlasticTrussTempl<is_ad>::computeQpStress()
{
  using std::abs;
  GenericReal<is_ad> strain_increment = _total_stretch[_qp] - _total_stretch_old[_qp];
  GenericReal<is_ad> trial_stress = _stress_old[_qp] + _youngs_modulus[_qp] * strain_increment;

  _hardening_variable[_qp] = _hardening_variable_old[_qp];
  _plastic_strain[_qp] = _plastic_strain_old[_qp];

  GenericReal<is_ad> yield_condition = abs(trial_stress) - _hardening_variable[_qp] - _yield_stress;
  unsigned int iteration = 0;
  GenericReal<is_ad> plastic_strain_increment = 0.0;
  GenericReal<is_ad> elastic_strain_increment = strain_increment;

  if (yield_condition > 0.0)
  {
    GenericReal<is_ad> residual = abs(trial_stress) - _hardening_variable[_qp] - _yield_stress -
                                  _youngs_modulus[_qp] * plastic_strain_increment;

    GenericReal<is_ad> reference_residual =
        abs(trial_stress) - _youngs_modulus[_qp] * plastic_strain_increment;

    while (abs(residual) > _absolute_tolerance &&
           abs(residual / reference_residual) > _relative_tolerance)
    {
      _hardening_variable[_qp] = computeHardeningValue(plastic_strain_increment);
      const Real hardening_slope = computeHardeningDerivative(plastic_strain_increment);

      GenericReal<is_ad> scalar = (abs(trial_stress) - _hardening_variable[_qp] - _yield_stress -
                                   _youngs_modulus[_qp] * plastic_strain_increment) /
                                  (_youngs_modulus[_qp] + hardening_slope);
      plastic_strain_increment += scalar;

      residual = abs(trial_stress) - _hardening_variable[_qp] - _yield_stress -
                 _youngs_modulus[_qp] * plastic_strain_increment;

      reference_residual = abs(trial_stress) - _youngs_modulus[_qp] * plastic_strain_increment;

      ++iteration;
      if (iteration > _max_its) // not converging
        throw MooseException("PlasticTruss: Plasticity model did not converge");
    }
    plastic_strain_increment *= MathUtils::sign(MetaPhysicL::raw_value(trial_stress));
    _plastic_strain[_qp] += plastic_strain_increment;
    elastic_strain_increment = strain_increment - plastic_strain_increment;
  }
  _elastic_stretch[_qp] = _total_stretch[_qp] - _plastic_strain[_qp];
  _axial_stress[_qp] = _stress_old[_qp] + _youngs_modulus[_qp] * elastic_strain_increment;
}

template <bool is_ad>
GenericReal<is_ad>
PlasticTrussTempl<is_ad>::computeHardeningValue(GenericReal<is_ad> scalar)
{
  using std::abs;
  if (_hardening_function)
  {
    const Real strain_old = _plastic_strain_old[_qp];
    if constexpr (is_ad)
      return _hardening_function->value(abs(strain_old) + scalar, ADPoint()) - _yield_stress;
    else
      return _hardening_function->value(abs(strain_old) + scalar) - _yield_stress;
  }

  return _hardening_variable_old[_qp] + _hardening_constant * scalar;
}

template <bool is_ad>
Real
PlasticTrussTempl<is_ad>::computeHardeningDerivative(GenericReal<is_ad> /*scalar*/)
{
  using std::abs;
  if (_hardening_function)
  {
    const Real strain_old = _plastic_strain_old[_qp];
    return _hardening_function->timeDerivative(abs(strain_old));
  }

  return _hardening_constant;
}

template class PlasticTrussTempl<false>;
template class PlasticTrussTempl<true>;
