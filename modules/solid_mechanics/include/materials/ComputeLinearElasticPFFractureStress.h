//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ComputePFFractureStressBase.h"
#include "MooseEnum.h"
#include "GuaranteeConsumer.h"

/**
 * Phase-field fracture
 * This class computes the stress and energy contribution for the
 * small strain Linear Elastic formulation of phase field fracture
 */
template <bool is_ad>
class ComputeLinearElasticPFFractureStressTempl : public ComputePFFractureStressBaseTempl<is_ad>,
                                                  public GuaranteeConsumer
{
  using Base = ComputePFFractureStressBaseTempl<is_ad>;

public:
  static InputParameters validParams();

  ComputeLinearElasticPFFractureStressTempl(const InputParameters & parameters);

  void initialSetup() override;

protected:
  virtual void computeQpStress() override;

  /**
   * Method to split elastic energy based on strain spectral decomposition
   * @param F_pos tensile part of total elastic energy
   * @param F_neg compressive part of total elastic energy
   */
  void computeStrainSpectral(GenericReal<is_ad> & F_pos, GenericReal<is_ad> & F_neg);

  /**
   * Method to split elastic energy based on strain volumetric/deviatoric decomposition
   * @param F_pos tensile part of total elastic energy
   * @param F_neg compressive part of total elastic energy
   */
  void computeStrainVolDev(GenericReal<is_ad> & F_pos, GenericReal<is_ad> & F_neg);

  /**
   * Method to split elastic energy based on stress spectral decomposition
   * @param F_pos tensile part of total elastic energy
   * @param F_neg compressive part of total elastic energy
   */
  void computeStressSpectral(GenericReal<is_ad> & F_pos, GenericReal<is_ad> & F_neg);

  /// Decomposittion type
  enum class Decomposition_type
  {
    strain_spectral,
    strain_vol_dev,
    stress_spectral,
    none
  } _decomposition_type;

  using Base::_barrier;
  using Base::_D;
  using Base::_d2Dd2c;
  using Base::_d2Ed2c;
  using Base::_d2Fdcdstrain;
  using Base::_d2Id2c;
  using Base::_dDdc;
  using Base::_dEdc;
  using Base::_dIdc;
  using Base::_dstress_dc;
  using Base::_E;
  using Base::_elasticity_tensor;
  using Base::_elasticity_tensor_name;
  using Base::_H;
  using Base::_H_old;
  using Base::_I;
  using Base::_mechanical_strain;
  using Base::_pressure;
  using Base::_qp;
  using Base::_stress;
  using Base::_use_current_hist;
  using Base::_use_snes_vi_solver;
};

using ComputeLinearElasticPFFractureStress = ComputeLinearElasticPFFractureStressTempl<false>;
using ADComputeLinearElasticPFFractureStress = ComputeLinearElasticPFFractureStressTempl<true>;
