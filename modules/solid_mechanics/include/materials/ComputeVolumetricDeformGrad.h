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
#include "DerivativeMaterialInterface.h"
#include "RankTwoTensor.h"

/**
 * ComputeVolumetricDeformGrad is the class to compute volumetric deformation gradient
 * Modification based on pre-multiplication to a deformation gradient
 * Can be used to form a chain of volumetric corections on deformation
 */
template <bool is_ad>
class ComputeVolumetricDeformGradTempl : public DerivativeMaterialInterface<Material>
{
public:
  static InputParameters validParams();

  ComputeVolumetricDeformGradTempl(const InputParameters & parameters);

protected:
  virtual void initQpStatefulProperties();
  virtual void computeQpProperties();
  virtual void createVolumetricDeformGrad();

  const GenericMaterialProperty<RankTwoTensor, is_ad> & _pre_deform_grad;
  GenericMaterialProperty<RankTwoTensor, is_ad> & _volumetric_deform_grad;
  GenericMaterialProperty<RankTwoTensor, is_ad> & _post_deform_grad;
};

using ComputeVolumetricDeformGrad = ComputeVolumetricDeformGradTempl<false>;
using ADComputeVolumetricDeformGrad = ComputeVolumetricDeformGradTempl<true>;
