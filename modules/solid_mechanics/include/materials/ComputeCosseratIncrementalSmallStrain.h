//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADComputeIncrementalStrainBase.h"

#include "ComputeIncrementalStrainBase.h"

/**
 * ComputeCosseratIncrementalSmallStrain defines various incremental versions
 * of the Cossserat strain tensor, assuming small strains.
 */
template <bool is_ad>
class ComputeCosseratIncrementalSmallStrainTempl
  : public std::conditional_t<is_ad, ADComputeIncrementalStrainBase, ComputeIncrementalStrainBase>
{
  using Base =
      std::conditional_t<is_ad, ADComputeIncrementalStrainBase, ComputeIncrementalStrainBase>;

public:
  static InputParameters validParams();

  ComputeCosseratIncrementalSmallStrainTempl(const InputParameters & parameters);

protected:
  virtual void computeQpProperties() override;

  virtual void initQpStatefulProperties() override;

  /// The non-AD incremental strain base already supplies this property.
  ADMaterialProperty<RankTwoTensor> * const _ad_deformation_gradient;

  /// the Cosserat curvature strain: curvature_ij = nabla_j CosseratRotation_i
  GenericMaterialProperty<RankTwoTensor, is_ad> & _curvature;

  /// the number of Cosserat rotation variables supplied by the user (must be 3 in current implementation)
  const unsigned int _nrots;

  /// The Cosserat rotations
  const std::vector<const GenericVariableValue<is_ad> *> _wc;

  /// The Cosserat rotations
  const std::vector<const VariableValue *> _wc_old;

  /// Grad(Cosserat rotation)
  const std::vector<const GenericVariableGradient<is_ad> *> _grad_wc;

  /// Grad(Cosserat rotation)
  const std::vector<const VariableGradient *> _grad_wc_old;

  /// the Cosserat curvature strain: curvature_ij = nabla_j CosseratRotation_i
  const MaterialProperty<RankTwoTensor> & _curvature_old;

  /// _curvature_increment = (curvature - _curvature_old)
  GenericMaterialProperty<RankTwoTensor, is_ad> & _curvature_increment;

  using Base::_dt;
  using Base::_grad_disp;
  using Base::_grad_disp_old;
  using Base::_mechanical_strain;
  using Base::_mechanical_strain_old;
  using Base::_qp;
  using Base::_rotation_increment;
  using Base::_strain_increment;
  using Base::_strain_rate;
  using Base::_total_strain;
  using Base::_total_strain_old;
};

using ComputeCosseratIncrementalSmallStrain = ComputeCosseratIncrementalSmallStrainTempl<false>;
using ADComputeCosseratIncrementalSmallStrain = ComputeCosseratIncrementalSmallStrainTempl<true>;
