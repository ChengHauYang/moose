//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "CrystalPlasticityTwinningKalidindiUpdate.h"
#include "libmesh/int_range.h"

registerMooseObject("SolidMechanicsApp", CrystalPlasticityTwinningKalidindiUpdate);
registerMooseObject("SolidMechanicsApp", ADCrystalPlasticityTwinningKalidindiUpdate);

template <bool is_ad>
InputParameters
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::validParams()
{
  using std::sqrt;
  InputParameters params = Base::validParams();
  params.addClassDescription(
      "Twinning propagation model based on Kalidindi's treatment of twinning in a FCC material");
  params.addParam<Real>(
      "initial_total_twin_volume_fraction",
      0.0,
      "The initial sum of the twin volume fraction across all twin systems in the crystal, if "
      "any. This value is distributed evenly across all twin systems in the crystal.");
  params.addRangeCheckedParam<Real>(
      "twin_reference_strain_rate",
      1.0e-3,
      "twin_reference_strain_rate>0",
      "The reference strain rate, gamma_o, for the power law plastic slip law "
      "due to twin propagation.");
  params.addRangeCheckedParam<Real>(
      "twin_strain_rate_sensitivity_exponent",
      0.05,
      "twin_strain_rate_sensitivity_exponent>0",
      "The strain rate sensitivity exponent for twin propagation power law "
      "strain rate calculation");
  params.addRangeCheckedParam<Real>(
      "characteristic_twin_shear",
      1.0 / sqrt(2.0),
      "characteristic_twin_shear>0",
      "The amount of shear that is associated with a twin in this cubic structure");
  params.addRangeCheckedParam<Real>(
      "initial_twin_lattice_friction",
      0.0,
      "initial_twin_lattice_friction>=0",
      "The initial value of the lattice friction for twin propogation, often "
      "calculated as a fraction of the Peierls strength");
  params.addRangeCheckedParam<Real>(
      "non_coplanar_coefficient_twin_hardening",
      8000.0,
      "non_coplanar_coefficient_twin_hardening>=0",
      "The factor to apply to the hardening of non-coplanar twin systems "
      "strength as a function of the volume fraction of twins");
  params.addRangeCheckedParam<Real>(
      "coplanar_coefficient_twin_hardening",
      800.0,
      "coplanar_coefficient_twin_hardening>=0",
      "Hardening coefficient for coplanar twin systems strength as a function of "
      "the volume fraction of twins");
  params.addRangeCheckedParam<Real>(
      "non_coplanar_twin_hardening_exponent",
      0.05,
      "non_coplanar_twin_hardening_exponent>=0",
      "Parameter used to increase the hardening of non-coplanar twin systems such that the "
      "propagation of twins on conplanar systems is favored at early deformation stages.");
  params.addRangeCheckedParam<Real>(
      "upper_limit_twin_volume_fraction",
      0.8,
      "upper_limit_twin_volume_fraction>0&upper_limit_twin_volume_fraction<=1",
      "The maximumum amount of twinning volume fraction allowed");

  return params;
}

template <bool is_ad>
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::CrystalPlasticityTwinningKalidindiUpdateTempl(
    const InputParameters & parameters)
  : Base(parameters),

    _total_twin_volume_fraction(this->template declareGenericProperty<Real, is_ad>(
        _base_name + "total_volume_fraction_twins")),
    _total_twin_volume_fraction_old(
        this->template getMaterialPropertyOld<Real>(_base_name + "total_volume_fraction_twins")),
    _initial_total_twin_volume_fraction(
        this->template getParam<Real>("initial_total_twin_volume_fraction")),
    _twin_volume_fraction(this->template declareGenericProperty<std::vector<Real>, is_ad>(
        _base_name + "twin_system_volume_fraction")),
    _twin_volume_fraction_old(this->template getMaterialPropertyOld<std::vector<Real>>(
        _base_name + "twin_system_volume_fraction")),
    _twin_volume_fraction_increment(this->template declareGenericProperty<std::vector<Real>, is_ad>(
        _base_name + "twin_system_volume_fraction_increment")),
    _reference_strain_rate(this->template getParam<Real>("twin_reference_strain_rate")),
    _rate_sensitivity_exponent(
        this->template getParam<Real>("twin_strain_rate_sensitivity_exponent")),
    _characteristic_twin_shear(this->template getParam<Real>("characteristic_twin_shear")),
    _twin_initial_lattice_friction(this->template getParam<Real>("initial_twin_lattice_friction")),
    _non_coplanar_coefficient_twin_hardening(
        this->template getParam<Real>("non_coplanar_coefficient_twin_hardening")),
    _coplanar_coefficient_twin_hardening(
        this->template getParam<Real>("coplanar_coefficient_twin_hardening")),
    _noncoplanar_exponent(this->template getParam<Real>("non_coplanar_twin_hardening_exponent")),
    _limit_twin_volume_fraction(this->template getParam<Real>("upper_limit_twin_volume_fraction")),

    // resize local caching vectors used for substepping
    _previous_substep_twin_resistance(_number_slip_systems, 0.0),
    _previous_substep_twin_volume_fraction(_number_slip_systems, 0.0),
    _twin_resistance_before_update(_number_slip_systems, 0.0),
    _twin_volume_fraction_before_update(_number_slip_systems, 0.0)
{
}

template <bool is_ad>
void
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::initQpStatefulProperties()
{
  Base::initQpStatefulProperties();

  // Resize constitutive-model specific material properties
  _twin_volume_fraction[_qp].resize(_number_slip_systems);

  // Set constitutive-model specific initial values from parameters
  _total_twin_volume_fraction[_qp] = _initial_total_twin_volume_fraction;
  const GenericReal<is_ad> twin_volume_fraction_per_system =
      _initial_total_twin_volume_fraction / _number_slip_systems;
  for (const auto i : make_range(_number_slip_systems))
  {
    _twin_volume_fraction[_qp][i] = twin_volume_fraction_per_system;
    _slip_resistance[_qp][i] = _twin_initial_lattice_friction;
    _slip_increment[_qp][i] = 0.0;
  }
}

template <bool is_ad>
void
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::setMaterialVectorSize()
{
  Base::setMaterialVectorSize();

  // Resize non-stateful material properties
  _twin_volume_fraction_increment[_qp].resize(_number_slip_systems);
}

template <bool is_ad>
void
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::setInitialConstitutiveVariableValues()
{
  _slip_resistance[_qp].assign(_slip_resistance_old[_qp].begin(), _slip_resistance_old[_qp].end());
  _previous_substep_twin_resistance.assign(_slip_resistance_old[_qp].begin(),
                                           _slip_resistance_old[_qp].end());

  _twin_volume_fraction[_qp].assign(_twin_volume_fraction_old[_qp].begin(),
                                    _twin_volume_fraction_old[_qp].end());
  _previous_substep_twin_volume_fraction.assign(_twin_volume_fraction_old[_qp].begin(),
                                                _twin_volume_fraction_old[_qp].end());
}

template <bool is_ad>
void
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::setSubstepConstitutiveVariableValues()
{
  _slip_resistance[_qp] = _previous_substep_twin_resistance;
  _twin_volume_fraction[_qp] = _previous_substep_twin_volume_fraction;
}

template <bool is_ad>
bool
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::calculateSlipRate()
{
  using std::pow;
  GenericReal<is_ad> total_twin_volume_fraction = 0.0;
  for (const auto i : make_range(_number_slip_systems))
    total_twin_volume_fraction += _twin_volume_fraction[_qp][i];

  if (total_twin_volume_fraction < _limit_twin_volume_fraction)
  {
    for (const auto i : make_range(_number_slip_systems))
    {
      if (_tau[_qp][i] > 0.0)
      {
        const GenericReal<is_ad> driving_force = (_tau[_qp][i] / _slip_resistance[_qp][i]);
        _slip_increment[_qp][i] = pow(driving_force, (1.0 / _rate_sensitivity_exponent)) *
                                  _reference_strain_rate * _substep_dt;
      }
      else // twin propagation is directional
        _slip_increment[_qp][i] = 0.0;

      // Check for allowable plastic strain due to twin propagation
      if (_slip_increment[_qp][i] > _slip_incr_tol)
      {
        if (_print_convergence_message)
          mooseWarning("Maximum allowable plastic slip increment due to twinning exceeded the "
                       "user-defined tolerance on twin system ",
                       i,
                       ", with a value of",
                       _slip_increment[_qp][i],
                       " when the increment tolerance is set at ",
                       _slip_incr_tol);

        return false;
      }
    }
  }
  else // Once reach the limit of volume fraction, all subsequent increments will be zero
    std::fill(_slip_increment[_qp].begin(), _slip_increment[_qp].end(), 0.0);

  return true;
}

template <bool is_ad>
void
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::calculateConstitutiveSlipDerivative(
    std::vector<GenericReal<is_ad>> & dslip_dtau)
{
  GenericReal<is_ad> total_twin_volume_fraction = 0.0;
  for (const auto i : make_range(_number_slip_systems))
    total_twin_volume_fraction += _twin_volume_fraction[_qp][i];

  // Once reach the limit of volume fraction, all plastic slip increments will be zero
  if (total_twin_volume_fraction >= _limit_twin_volume_fraction)
    std::fill(dslip_dtau.begin(), dslip_dtau.end(), 0.0);
  else
  {
    for (const auto i : make_range(_number_slip_systems))
    {
      if (_tau[_qp][i] <= 0.0)
        dslip_dtau[i] = 0.0;
      else
        dslip_dtau[i] =
            _slip_increment[_qp][i] / (_rate_sensitivity_exponent * _tau[_qp][i]) * _substep_dt;
    }
  }
}

template <bool is_ad>
bool
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::areConstitutiveStateVariablesConverged()
{
  if (this->isConstitutiveStateVariableConverged(_twin_volume_fraction[_qp],
                                                 _twin_volume_fraction_before_update,
                                                 _previous_substep_twin_volume_fraction,
                                                 _rel_state_var_tol) &&
      this->isConstitutiveStateVariableConverged(_slip_resistance[_qp],
                                                 _twin_resistance_before_update,
                                                 _previous_substep_twin_resistance,
                                                 _resistance_tol))
    return true;
  return false;
}

template <bool is_ad>
void
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::updateSubstepConstitutiveVariableValues()
{
  _previous_substep_twin_resistance = _slip_resistance[_qp];
  _previous_substep_twin_volume_fraction = _twin_volume_fraction[_qp];
}

template <bool is_ad>
void
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::cacheStateVariablesBeforeUpdate()
{
  _twin_resistance_before_update = _slip_resistance[_qp];
  _twin_volume_fraction_before_update = _twin_volume_fraction[_qp];
}

template <bool is_ad>
void
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::calculateStateVariableEvolutionRateComponent()
{
  for (const auto i : make_range(_number_slip_systems))
    _twin_volume_fraction_increment[_qp][i] =
        _slip_increment[_qp][i] / _characteristic_twin_shear * _substep_dt;
}

template <bool is_ad>
bool
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::updateStateVariables()
{
  if (calculateTwinVolumeFraction())
    return true;
  else
    return false;
}

template <bool is_ad>
bool
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::calculateTwinVolumeFraction()
{
  _total_twin_volume_fraction[_qp] = 0.0;

  for (const auto i : make_range(_number_slip_systems))
  {
    if (_previous_substep_twin_volume_fraction[i] < _zero_tol &&
        _twin_volume_fraction_increment[_qp][i] < 0.0)
      _twin_volume_fraction_increment[_qp][i] = _previous_substep_twin_volume_fraction[i];
    else
      _twin_volume_fraction[_qp][i] =
          _previous_substep_twin_volume_fraction[i] + _twin_volume_fraction_increment[_qp][i];

    if (_twin_volume_fraction[_qp][i] < 0.0)
    {
      if (_print_convergence_message)
        mooseWarning("A negative twin volume fraction value was computed: ",
                     _twin_volume_fraction[_qp][i],
                     " on twin system ",
                     i);
      return false;
    }
    else
      _total_twin_volume_fraction[_qp] += _twin_volume_fraction[_qp][i];
  }

  if ((_total_twin_volume_fraction[_qp] - _limit_twin_volume_fraction) >
      (_rel_state_var_tol * _limit_twin_volume_fraction))
  {
    if (_print_convergence_message)
      mooseWarning("Maximum allowable twin volume fraction limit exceeded with a value of ",
                   _total_twin_volume_fraction[_qp],
                   " when the limit is set as ",
                   _limit_twin_volume_fraction,
                   " with a user-set tolerance value of ",
                   _rel_state_var_tol);

    return false;
  }
  else
  {
    calculateTwinResistance();
    return true;
  }
}

template <bool is_ad>
void
CrystalPlasticityTwinningKalidindiUpdateTempl<is_ad>::calculateTwinResistance()
{
  using std::pow;
  DenseVector<GenericReal<is_ad>> twin_hardening_increment(_number_slip_systems);

  for (const auto i : make_range(_number_slip_systems))
  {
    twin_hardening_increment(i) = 0.0;
    for (const auto j : make_range(_number_slip_systems))
    {
      if (MooseUtils::relativeFuzzyEqual(_slip_plane_normal[j](0), _slip_plane_normal[i](0)) &&
          MooseUtils::relativeFuzzyEqual(_slip_plane_normal[j](1), _slip_plane_normal[i](1)))
      // If the first two are the same, the third index will have to be as well
      {
        if (_slip_increment[_qp][j] > 0.0)
          twin_hardening_increment(i) += _coplanar_coefficient_twin_hardening *
                                         _total_twin_volume_fraction[_qp] *
                                         _twin_volume_fraction[_qp][j];
      }
      else // assume non-coplanar
      {
        if (_slip_increment[_qp][j] > 0.0)
          twin_hardening_increment(i) +=
              _non_coplanar_coefficient_twin_hardening *
              pow(_total_twin_volume_fraction[_qp], _noncoplanar_exponent) *
              _twin_volume_fraction[_qp][j];
      }
    }
  }

  for (const auto i : make_range(_number_slip_systems))
  {
    twin_hardening_increment(i) *= _characteristic_twin_shear;
    if (twin_hardening_increment(i) <= 0.0)
      _slip_resistance[_qp][i] = _previous_substep_twin_resistance[i];
    else
      _slip_resistance[_qp][i] = twin_hardening_increment(i) + _previous_substep_twin_resistance[i];
  }
}

template class CrystalPlasticityTwinningKalidindiUpdateTempl<false>;
template class CrystalPlasticityTwinningKalidindiUpdateTempl<true>;
