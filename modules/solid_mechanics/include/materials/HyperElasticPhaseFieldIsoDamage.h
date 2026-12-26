//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "FiniteStrainHyperElasticViscoPlastic.h"

/**
 * This class solves visco plastic model based on isotropically damaged stress
 * The damage parameter is obtained from phase field fracture kernel
 * Computes undamaged elastic strain energy and associated tensors used in phase field fracture
 * kernel
 */
template <bool is_ad>
class HyperElasticPhaseFieldIsoDamageTempl : public FiniteStrainHyperElasticViscoPlasticTempl<is_ad>
{
  using Base = FiniteStrainHyperElasticViscoPlasticTempl<is_ad>;

public:
  static InputParameters validParams();

  HyperElasticPhaseFieldIsoDamageTempl(const InputParameters & parameters);

protected:
  /// This function computes PK2 stress
  void computePK2StressAndDerivative() override;
  /**
   * This function computes PK2 stress modified to account for damage
   * Computes numerical stiffness if flag is true
   * Computes undamaged elastic strain energy and associated tensors
   */
  virtual void computeDamageStress();
  /// This function computes numerical stiffness
  virtual void computeNumStiffness();
  /// This function computes tensors used to construct diagonal and off-diagonal Jacobian
  void computeQpJacobian() override;

  /// Flag to compute numerical stiffness
  bool _num_stiffness;
  /// Small stiffness of completely damaged material point
  Real _kdamage;
  /// Use current value of history variable
  bool _use_current_hist;
  /// Material property defining crack width, declared elsewhere
  const GenericMaterialProperty<Real, is_ad> & _l;
  /// Material property defining gc parameter, declared elsewhere
  const GenericMaterialProperty<Real, is_ad> & _gc;
  /// Used in numerical stiffness calculation to check near zero values
  Real _zero_tol;
  /// Perturbation value for near zero or zero strain components
  Real _zero_pert;
  /// Perturbation value for strain components
  Real _pert_val;
  /// Compupled damage variable
  const GenericVariableValue<is_ad> & _c;
  /// Flag to save couple material properties
  bool _save_state;

  GenericMaterialProperty<RankTwoTensor, is_ad> & _dstress_dc;

  GenericRankTwoTensor<is_ad> _pk2_tmp, _dG0_dee, _dpk2_dc;
  GenericRankFourTensor<is_ad> _dpk2_dee;
  std::vector<RankTwoTensor> _etens;

  /// Elastic energy and derivatives, declared in this material
  GenericMaterialProperty<Real, is_ad> & _F;
  GenericMaterialProperty<Real, is_ad> & _dFdc;
  GenericMaterialProperty<Real, is_ad> & _d2Fdc2;
  GenericMaterialProperty<RankTwoTensor, is_ad> & _d2Fdcdstrain;

  /// History variable that prevents crack healing, declared in this material
  GenericMaterialProperty<Real, is_ad> & _hist;

  /// Old value of history variable
  const MaterialProperty<Real> & _hist_old;

  using Base::_base_name;
  using Base::_dce_dfe;
  using Base::_dee_dce;
  using Base::_df_dstretch_inc;
  using Base::_dfe_df;
  using Base::_dpk2_dce;
  using Base::_dpk2_dfe;
  using Base::_ee;
  using Base::_elasticity_tensor;
  using Base::_fe;
  using Base::_pk2;
  using Base::_qp;
};

using HyperElasticPhaseFieldIsoDamage = HyperElasticPhaseFieldIsoDamageTempl<false>;
using ADHyperElasticPhaseFieldIsoDamage = HyperElasticPhaseFieldIsoDamageTempl<true>;
