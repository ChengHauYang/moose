//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "LinearElasticTruss.h"

template <bool is_ad>
class PlasticTrussTempl : public LinearElasticTrussTempl<is_ad>
{
  using Base = LinearElasticTrussTempl<is_ad>;

public:
  static InputParameters validParams();

  PlasticTrussTempl(const InputParameters & parameters);

protected:
  virtual void computeQpStrain() override;
  virtual void computeQpStress() override;
  virtual void initQpStatefulProperties() override;

  virtual GenericReal<is_ad> computeHardeningValue(GenericReal<is_ad> scalar);
  virtual Real computeHardeningDerivative(GenericReal<is_ad> scalar);

  //  yield stress and hardening property input
  Real _yield_stress;
  const Real _hardening_constant;
  const Function * const _hardening_function;

  /// convergence tolerance
  Real _absolute_tolerance;
  Real _relative_tolerance;

  const MaterialProperty<Real> & _total_stretch_old;
  GenericMaterialProperty<Real, is_ad> & _plastic_strain;
  const MaterialProperty<Real> & _plastic_strain_old;
  const MaterialProperty<Real> & _stress_old;

  GenericMaterialProperty<Real, is_ad> & _hardening_variable;
  const MaterialProperty<Real> & _hardening_variable_old;

  /// maximum no. of iterations
  const unsigned int _max_its;

  using Base::_axial_stress;
  using Base::_base_name;
  using Base::_current_length;
  using Base::_elastic_stretch;
  using Base::_origin_length;
  using Base::_qp;
  using Base::_total_stretch;
  using Base::_youngs_modulus;
};

using PlasticTruss = PlasticTrussTempl<false>;
using ADPlasticTruss = PlasticTrussTempl<true>;
