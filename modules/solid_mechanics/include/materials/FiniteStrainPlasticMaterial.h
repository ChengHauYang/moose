//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADComputeStressBase.h"

// Original class author: A.M. Jokisaari,  O. Heinonen

#include "ComputeStressBase.h"

/**
 * FiniteStrainPlasticMaterial implements rate-independent associative J2 plasticity
 * with isotropic hardening in the finite-strain framework.
 * Yield function = sqrt(3*s_ij*s_ij/2) - K(equivalent plastic strain)
 * where s_ij = stress_ij - delta_ij*trace(stress)/3 is the deviatoric stress
 * and K is the yield stress, specified as a piecewise-linear function by the user.
 * Integration is performed in an incremental manner using Newton Raphson.
 */
template <bool is_ad>
class FiniteStrainPlasticMaterialTempl
  : public std::conditional_t<is_ad, ADComputeStressBase, ComputeStressBase>
{
  using Base = std::conditional_t<is_ad, ADComputeStressBase, ComputeStressBase>;

public:
  static InputParameters validParams();

  FiniteStrainPlasticMaterialTempl(const InputParameters & parameters);

protected:
  virtual void computeQpStress() override;
  virtual void initQpStatefulProperties() override;
  std::vector<Real> _yield_stress_vector;
  GenericMaterialProperty<RankTwoTensor, is_ad> & _plastic_strain;
  const MaterialProperty<RankTwoTensor> & _plastic_strain_old;
  GenericMaterialProperty<Real, is_ad> & _eqv_plastic_strain;
  const MaterialProperty<Real> & _eqv_plastic_strain_old;
  /// The old stress tensor
  const MaterialProperty<RankTwoTensor> & _stress_old;
  const GenericMaterialProperty<RankTwoTensor, is_ad> & _strain_increment;
  const GenericMaterialProperty<RankTwoTensor, is_ad> & _rotation_increment;
  /// Name of the elasticity tensor material property
  const std::string _elasticity_tensor_name;
  /// Elasticity tensor material property
  const GenericMaterialProperty<RankFourTensor, is_ad> & _elasticity_tensor;
  Real _rtol;
  Real _ftol;
  Real _eptol;

  // outer and mixed product of the delta function tensors
  GenericRankFourTensor<is_ad> _deltaOuter, _deltaMixed;

  /**
   * Implements the return map
   * @param sig_old  The stress at the previous "time" step
   * @param eqvpstrain_old  The equivalent plastic strain at the previous "time" step
   * @param plastic_strain_old  The value of plastic strain at the previous "time" step
   * @param delta_d  The total strain increment for this "time" step
   * @param E_ijkl   The elasticity tensor.  If no plasticity then sig_new = sig_old +
   * E_ijkl*delta_d
   * @param sig      The stress after returning to the yield surface   (this is an output variable)
   * @param eqvpstrain  The equivalent plastic strain after returning to the yield surface (this is
   * an output variable)
   * @param plastic_strain   The value of plastic strain after returning to the yield surface (this
   * is an output variable)
   * Note that this algorithm doesn't do any rotations.  In order to find the
   * final stress and plastic_strain, sig and plastic_strain must be rotated using
   * _rotation_increment.
   */
  virtual void returnMap(const RankTwoTensor & sig_old,
                         const Real eqvpstrain_old,
                         const RankTwoTensor & plastic_strain_old,
                         const GenericRankTwoTensor<is_ad> & delta_d,
                         const GenericRankFourTensor<is_ad> & E_ijkl,
                         GenericRankTwoTensor<is_ad> & sig,
                         GenericReal<is_ad> & eqvpstrain,
                         GenericRankTwoTensor<is_ad> & plastic_strain);

  /**
   * Calculates the yield function
   * @param stress the stress at which to calculate the yield function
   * @param yield_stress the current value of the yield stress
   * @return equivalentstress - yield_stress
   */
  virtual GenericReal<is_ad> yieldFunction(const GenericRankTwoTensor<is_ad> & stress,
                                           const GenericReal<is_ad> yield_stress);

  /**
   * Derivative of yieldFunction with respect to the stress
   */
  virtual GenericRankTwoTensor<is_ad>
  dyieldFunction_dstress(const GenericRankTwoTensor<is_ad> & stress);

  /**
   * Derivative of yieldFunction with respect to the equivalent plastic strain
   */
  virtual GenericReal<is_ad>
  dyieldFunction_dinternal(const GenericReal<is_ad> equivalent_plastic_strain);

  /**
   * Flow potential, which in this case is just dyieldFunction_dstress
   * because we are doing associative flow, and hence does not depend
   * on the internal hardening parameter equivalent_plastic_strain
   */
  virtual GenericRankTwoTensor<is_ad> flowPotential(const GenericRankTwoTensor<is_ad> & stress);

  /**
   * The internal potential.  For associative J2 plasticity this is just -1
   */
  virtual GenericReal<is_ad> internalPotential();

  /**
   * Equivalent stress
   */
  GenericReal<is_ad> getSigEqv(const GenericRankTwoTensor<is_ad> & stress);

  /**
   * Evaluates the derivative d(resid_ij)/d(sig_kl), where
   * resid_ij = flow_incr*flowPotential_ij - (E^{-1}(trial_stress - sig))_ij
   * @param sig stress
   * @param E_ijkl elasticity tensor (sig = E*(strain - plastic_strain))
   * @param flow_incr consistency parameter
   * @param dresid_dsig the required derivative (this is an output variable)
   */
  virtual void getJac(const GenericRankTwoTensor<is_ad> & sig,
                      const GenericRankFourTensor<is_ad> & E_ijkl,
                      GenericReal<is_ad> flow_incr,
                      GenericRankFourTensor<is_ad> & dresid_dsig);

  /**
   * yield stress as a function of equivalent plastic strain.
   * This is a piecewise linear function entered by the user in the yield_stress vector
   */
  GenericReal<is_ad> getYieldStress(const GenericReal<is_ad> equivalent_plastic_strain);

  /**
   * d(yieldstress)/d(equivalent plastic strain)
   */
  GenericReal<is_ad>
  getdYieldStressdPlasticStrain(const GenericReal<is_ad> equivalent_plastic_strain);

  /// make i,j,k,l available as tensor indices for mixedProduct
  usingTensorIndices(i_, j_, k_, l_);

  using Base::_base_name;
  using Base::_elastic_strain;
  using Base::_mechanical_strain;
  using Base::_qp;
  using Base::_stress;
};

using FiniteStrainPlasticMaterial = FiniteStrainPlasticMaterialTempl<false>;
using ADFiniteStrainPlasticMaterial = FiniteStrainPlasticMaterialTempl<true>;
