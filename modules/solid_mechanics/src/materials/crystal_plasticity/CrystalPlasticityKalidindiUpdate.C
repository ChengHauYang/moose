//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "CrystalPlasticityKalidindiUpdate.h"
#include "libmesh/int_range.h"

registerMooseObject("SolidMechanicsApp", CrystalPlasticityKalidindiUpdate);
registerMooseObject("SolidMechanicsApp", ADCrystalPlasticityKalidindiUpdate);

template <bool is_ad>
InputParameters
CrystalPlasticityKalidindiUpdateTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addClassDescription("Kalidindi version of homogeneous crystal plasticity.");
  params.addParam<Real>("r", 1.0, "Latent hardening coefficient");
  params.addParam<Real>("h", 541.5, "hardening constants");
  params.addParam<Real>("t_sat", 109.8, "saturated slip system strength");
  params.addParam<Real>("gss_a", 2.5, "coefficient for hardening");
  params.addParam<Real>("ao", 0.001, "slip rate coefficient");
  params.addParam<Real>("xm", 0.1, "exponent for slip rate");
  params.addParam<Real>("gss_initial", 60.8, "initial lattice friction strength of the material");

  params.addParam<MaterialPropertyName>(
      "total_twin_volume_fraction",
      "Total twin volume fraction, if twinning is considered in the simulation");

  return params;
}

template <bool is_ad>
CrystalPlasticityKalidindiUpdateTempl<is_ad>::CrystalPlasticityKalidindiUpdateTempl(
    const InputParameters & parameters)
  : Base(parameters),
    // Constitutive values
    _r(this->template getParam<Real>("r")),
    _h(this->template getParam<Real>("h")),
    _tau_sat(this->template getParam<Real>("t_sat")),
    _gss_a(this->template getParam<Real>("gss_a")),
    _ao(this->template getParam<Real>("ao")),
    _xm(this->template getParam<Real>("xm")),
    _gss_initial(this->template getParam<Real>("gss_initial")),

    // resize vectors used in the consititutive slip hardening
    _hb(_number_slip_systems, 0.0),
    _slip_resistance_increment(_number_slip_systems, 0.0),

    // resize local caching vectors used for substepping
    _previous_substep_slip_resistance(_number_slip_systems, 0.0),
    _slip_resistance_before_update(_number_slip_systems, 0.0),

    // Twinning contributions, if used
    _include_twinning_in_Lp(parameters.isParamValid("total_twin_volume_fraction")),
    _twin_volume_fraction_total(
        _include_twinning_in_Lp
            ? &this->template getMaterialPropertyOld<Real>("total_twin_volume_fraction")
            : nullptr)
{
}

template <bool is_ad>
void
CrystalPlasticityKalidindiUpdateTempl<is_ad>::initQpStatefulProperties()
{
  Base::initQpStatefulProperties();
  for (const auto i : make_range(_number_slip_systems))
  {
    _slip_resistance[_qp][i] = _gss_initial;
    _slip_increment[_qp][i] = 0.0;
  }
}

template <bool is_ad>
void
CrystalPlasticityKalidindiUpdateTempl<is_ad>::setInitialConstitutiveVariableValues()
{
  // Would also set old dislocation densities here if included in this model
  _slip_resistance[_qp].assign(_slip_resistance_old[_qp].begin(), _slip_resistance_old[_qp].end());
  _previous_substep_slip_resistance.assign(_slip_resistance_old[_qp].begin(),
                                           _slip_resistance_old[_qp].end());
}

template <bool is_ad>
void
CrystalPlasticityKalidindiUpdateTempl<is_ad>::setSubstepConstitutiveVariableValues()
{
  // Would also set substepped dislocation densities here if included in this model
  _slip_resistance[_qp] = _previous_substep_slip_resistance;
}

template <bool is_ad>
bool
CrystalPlasticityKalidindiUpdateTempl<is_ad>::calculateSlipRate()
{
  using std::abs, std::pow;
  for (const auto i : make_range(_number_slip_systems))
  {
    _slip_increment[_qp][i] = _ao * pow(abs(_tau[_qp][i] / _slip_resistance[_qp][i]), 1.0 / _xm);
    if (_tau[_qp][i] < 0.0)
      _slip_increment[_qp][i] *= -1.0;

    if (abs(_slip_increment[_qp][i]) * _substep_dt > _slip_incr_tol)
    {
      if (_print_convergence_message)
        mooseWarning("Maximum allowable slip increment exceeded ",
                     abs(_slip_increment[_qp][i]) * _substep_dt);

      return false;
    }
  }
  return true;
}

template <bool is_ad>
void
CrystalPlasticityKalidindiUpdateTempl<is_ad>::calculateEquivalentSlipIncrement(
    GenericRankTwoTensor<is_ad> & equivalent_slip_increment)
{
  if (_include_twinning_in_Lp)
  {
    for (const auto i : make_range(_number_slip_systems))
      equivalent_slip_increment += (1.0 - (*_twin_volume_fraction_total)[_qp]) *
                                   _flow_direction[_qp][i] * _slip_increment[_qp][i] * _substep_dt;
  }
  else // if no twinning volume fraction material property supplied, use base class
    Base::calculateEquivalentSlipIncrement(equivalent_slip_increment);
}

template <bool is_ad>
void
CrystalPlasticityKalidindiUpdateTempl<is_ad>::calculateConstitutiveSlipDerivative(
    std::vector<GenericReal<is_ad>> & dslip_dtau)
{
  using std::abs, std::pow;
  for (const auto i : make_range(_number_slip_systems))
  {
    if (MooseUtils::absoluteFuzzyEqual(_tau[_qp][i], 0.0))
      dslip_dtau[i] = 0.0;
    else
      dslip_dtau[i] = _ao / _xm *
                      pow(abs(_tau[_qp][i] / _slip_resistance[_qp][i]), 1.0 / _xm - 1.0) /
                      _slip_resistance[_qp][i];
  }
}

template <bool is_ad>
bool
CrystalPlasticityKalidindiUpdateTempl<is_ad>::areConstitutiveStateVariablesConverged()
{
  return this->isConstitutiveStateVariableConverged(_slip_resistance[_qp],
                                                    _slip_resistance_before_update,
                                                    _previous_substep_slip_resistance,
                                                    _resistance_tol);
}

template <bool is_ad>
void
CrystalPlasticityKalidindiUpdateTempl<is_ad>::updateSubstepConstitutiveVariableValues()
{
  // Would also set substepped dislocation densities here if included in this model
  _previous_substep_slip_resistance = _slip_resistance[_qp];
}

template <bool is_ad>
void
CrystalPlasticityKalidindiUpdateTempl<is_ad>::cacheStateVariablesBeforeUpdate()
{
  _slip_resistance_before_update = _slip_resistance[_qp];
}

template <bool is_ad>
void
CrystalPlasticityKalidindiUpdateTempl<is_ad>::calculateStateVariableEvolutionRateComponent()
{
  using std::abs, std::pow;
  for (const auto i : make_range(_number_slip_systems))
  {
    // Clear out increment from the previous iteration
    _slip_resistance_increment[i] = 0.0;

    _hb[i] = _h * pow(abs(1.0 - _slip_resistance[_qp][i] / _tau_sat), _gss_a);
    const GenericReal<is_ad> hsign = 1.0 - _slip_resistance[_qp][i] / _tau_sat;
    if (hsign < 0.0)
      _hb[i] *= -1.0;
  }

  for (const auto i : make_range(_number_slip_systems))
  {
    for (const auto j : make_range(_number_slip_systems))
    {
      unsigned int iplane, jplane;
      iplane = i / 3;
      jplane = j / 3;

      if (iplane == jplane) // self vs. latent hardening
        _slip_resistance_increment[i] +=
            abs(_slip_increment[_qp][j]) * _hb[j]; // q_{ab} = 1.0 for self hardening
      else
        _slip_resistance_increment[i] +=
            abs(_slip_increment[_qp][j]) * _r * _hb[j]; // latent hardenign
    }
  }
}

template <bool is_ad>
bool
CrystalPlasticityKalidindiUpdateTempl<is_ad>::updateStateVariables()
{
  // Now perform the check to see if the slip system should be updated
  for (const auto i : make_range(_number_slip_systems))
  {
    _slip_resistance_increment[i] *= _substep_dt;
    if (_previous_substep_slip_resistance[i] < _zero_tol && _slip_resistance_increment[i] < 0.0)
      _slip_resistance[_qp][i] = _previous_substep_slip_resistance[i];
    else
      _slip_resistance[_qp][i] =
          _previous_substep_slip_resistance[i] + _slip_resistance_increment[i];

    if (_slip_resistance[_qp][i] < 0.0)
      return false;
  }
  return true;
}

template class CrystalPlasticityKalidindiUpdateTempl<false>;
template class CrystalPlasticityKalidindiUpdateTempl<true>;
