//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "CZMComputeLocalTractionTotalBase.h"

/**
 * Implementation of the mixed mode bilinear traction separation law
 * described in Mixed-Mode Decohesion Finite Elements for the Simulation of Delamination in
 *Composite Materials, Pedro P. Camanho and Carlos G. Davila, NASA/TM-2002-211737
 **/
template <bool is_ad>
class BiLinearMixedModeTractionTempl : public GenericCZMComputeLocalTractionTotalBase<is_ad>
{
  using Base = GenericCZMComputeLocalTractionTotalBase<is_ad>;

public:
  static InputParameters validParams();
  BiLinearMixedModeTractionTempl(const InputParameters & parameters);

protected:
  virtual void initQpStatefulProperties() override;

  /// The traction-separation law
  GenericRealVectorValue<is_ad> computeTraction() override;

  /// Compute the total traction derivatives w.r.t. the interface displacement jump
  RankTwoTensor computeTractionDerivatives();

  // The damage evolution law
  virtual void computeDamage();

  /// Penalty elastic stiffness
  const Real _K;

  ///@{
  /// damage variable
  GenericMaterialProperty<Real, is_ad> & _d;
  const MaterialProperty<Real> & _d_old;
  ///@}

  /// old interface displacement jump value
  const MaterialProperty<RealVectorValue> & _interface_displacement_jump_old;

  // @{
  // The parameters in the damage evolution law
  GenericMaterialProperty<Real, is_ad> & _delta_init;
  GenericMaterialProperty<Real, is_ad> & _delta_final;
  GenericMaterialProperty<Real, is_ad> & _delta_m;
  // @}

  /// Mode I critical fracture toughness
  const GenericMaterialProperty<Real, is_ad> & _GI_c;

  /// Mode II critical fracture toughness
  const GenericMaterialProperty<Real, is_ad> & _GII_c;

  /// The normal strength
  const GenericMaterialProperty<Real, is_ad> & _N;

  /// The shear strength
  const GenericMaterialProperty<Real, is_ad> & _S;

  /// The B-K power law parameter
  const Real _eta;

  /// The mode mixity ratio
  GenericMaterialProperty<Real, is_ad> & _beta;

  /// The viscosity
  const Real _viscosity;

  /// mixed mode propagation criterion
  enum class MixedModeCriterion
  {
    POWER_LAW,
    BK
  } _criterion;

private:
  // Compute mode mixity ratio
  void computeModeMixity();

  // Compute relative displacement jump at damage initiation
  void computeCriticalDisplacementJump();

  // Compute relative displacement jump at full degradation
  void computeFinalDisplacementJump();

  // Compute mixed mode relative displacement
  void computeEffectiveDisplacementJump();

  // @{
  // Parameters to improve numerical convergence
  const bool _lag_mode_mixity;
  const bool _lag_disp_jump;
  const Real _alpha;
  // @}

  // @{
  // Intermediate derivatives used in the chain rule for computing the derivative of damage w.r.t.
  // displacement jumps
  RealVectorValue _dbeta_ddelta;
  RealVectorValue _ddelta_init_ddelta;
  RealVectorValue _ddelta_final_ddelta;
  RealVectorValue _ddelta_m_ddelta;
  RealVectorValue _dd_ddelta;
  // @}

  using Base::_base_name;
  using Base::_dt;
  using Base::_interface_displacement_jump;
  using Base::_qp;
};

using BiLinearMixedModeTraction = BiLinearMixedModeTractionTempl<false>;
using ADBiLinearMixedModeTraction = BiLinearMixedModeTractionTempl<true>;
