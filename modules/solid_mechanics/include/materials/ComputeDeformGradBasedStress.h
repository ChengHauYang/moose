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
 * ComputeDeformGradBasedStress computes stress based on lagrangian strain definition
 */
template <bool is_ad>
class ComputeDeformGradBasedStressTempl : public DerivativeMaterialInterface<Material>
{
public:
  static InputParameters validParams();

  ComputeDeformGradBasedStressTempl(const InputParameters & parameters);

protected:
  virtual void initQpStatefulProperties();
  virtual void computeQpProperties();
  virtual void computeQpStress();

  const GenericMaterialProperty<RankTwoTensor, is_ad> & _deformation_gradient;
  const GenericMaterialProperty<RankFourTensor, is_ad> & _elasticity_tensor;

  /// The stress tensor to be calculated
  GenericMaterialProperty<RankTwoTensor, is_ad> & _stress;

  GenericMaterialProperty<RankFourTensor, is_ad> & _Jacobian_mult;
};

using ComputeDeformGradBasedStress = ComputeDeformGradBasedStressTempl<false>;
using ADComputeDeformGradBasedStress = ComputeDeformGradBasedStressTempl<true>;
