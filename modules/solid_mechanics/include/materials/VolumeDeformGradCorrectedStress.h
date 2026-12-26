//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Material.h"
#include "RankTwoTensor.h"
#include "RankFourTensor.h"
#include "RotationTensor.h"
#include "DerivativeMaterialInterface.h"

/**
 * VolumeDeformGradCorrectedStress transforms the Cauchy stress calculated in the previous
 *configuration to its configuration
 **/
template <bool is_ad>
class VolumeDeformGradCorrectedStressTempl : public DerivativeMaterialInterface<Material>
{
public:
  static InputParameters validParams();

  VolumeDeformGradCorrectedStressTempl(const InputParameters & parameters);

protected:
  virtual void initQpStatefulProperties();
  virtual void computeQpProperties();
  virtual void computeQpStress();

  const GenericMaterialProperty<RankTwoTensor, is_ad> & _pre_stress;
  const GenericMaterialProperty<RankTwoTensor, is_ad> & _deformation_gradient;
  const GenericMaterialProperty<RankFourTensor, is_ad> * const _pre_Jacobian_mult;

  /// The stress tensor transformed to the current configuration
  GenericMaterialProperty<RankTwoTensor, is_ad> & _stress;
  GenericMaterialProperty<RankFourTensor, is_ad> * const _Jacobian_mult;
};

using VolumeDeformGradCorrectedStress = VolumeDeformGradCorrectedStressTempl<false>;
using ADVolumeDeformGradCorrectedStress = VolumeDeformGradCorrectedStressTempl<true>;
