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
#include "HomogenizationInterface.h"

/// Calculate the tensor corresponding to homogenization gradient
///
/// This class takes a scalar field of the right size representing a
/// constant deformation gradient over the domain and casts it into
/// a RankTwo material property
///
template <bool is_ad>
class ComputeHomogenizedLagrangianStrainTempl : public HomogenizationInterface<Material>
{
public:
  static InputParameters validParams();
  ComputeHomogenizedLagrangianStrainTempl(const InputParameters & parameters);

protected:
  virtual void computeQpProperties() override;

protected:
  /// The base name for material properties
  const std::string _base_name;

  /// ScalarVariable with the field
  const GenericVariableValue<is_ad> & _macro_gradient;

  /// Unwrapped into a tensor
  GenericMaterialProperty<RankTwoTensor, is_ad> & _homogenization_contribution;
};

using ComputeHomogenizedLagrangianStrain = ComputeHomogenizedLagrangianStrainTempl<false>;
using ADComputeHomogenizedLagrangianStrain = ComputeHomogenizedLagrangianStrainTempl<true>;
