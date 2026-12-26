//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "StressUpdateBase.h"

/// Lift a multi-parameter return mapping into AD with its algorithmic tangent.
/// The wrapped model owns the internal variables and active-set selection.
class ADMultiParameterPlasticityStressUpdate : public ADStressUpdateBase
{
public:
  static InputParameters validParams();
  ADMultiParameterPlasticityStressUpdate(const InputParameters & parameters);
  void initialSetup() override;
  bool requiresIsotropicTensor() override;
  void propagateQpStatefulProperties() override;
  Real computeTimeStepLimit() override;

protected:
  void updateState(ADRankTwoTensor & strain_increment,
                   ADRankTwoTensor & inelastic_strain_increment,
                   const ADRankTwoTensor & rotation_increment,
                   ADRankTwoTensor & stress_new,
                   const RankTwoTensor & stress_old,
                   const ADRankFourTensor & elasticity_tensor,
                   const RankTwoTensor & elastic_strain_old,
                   bool compute_full_tangent_operator,
                   RankFourTensor & tangent_operator) override;

  /// Look up the model when the driver checks isotropy or during initial setup, whichever is first.
  StressUpdateBase & model();
  StressUpdateBase * _model;
  const ADMaterialProperty<RankFourTensor> * const _compliance;
};
