//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADKernelScalarBase.h"
#include "GradientOperator.h"
#include "GuaranteeConsumer.h"
#include "HomogenizationInterface.h"

/// Integrate PK1 on the reference mesh or Cauchy stress on the spatial mesh.
template <class G, bool updated = false, bool plane_stress = false>
class ADLagrangianStressDivergence : public ADKernelScalarBase, public G, public GuaranteeConsumer
{
public:
  static InputParameters validParams();
  ADLagrangianStressDivergence(const InputParameters & parameters);
  void initialSetup() override;

protected:
  void precalculateResidual() override;
  ADReal computeQpResidual() override;
  const std::string _base_name;
  const unsigned int _component;
  const ADMaterialProperty<RankTwoTensor> & _stress;
  bool _large_kinematics;
  /// Incremental F-bar also corrects the volumetric part of the test gradient.
  const ADMaterialProperty<RankTwoTensor> * const _F;
  std::vector<ADReal> _mean_gradient;
};
using ADTotalLagrangianStressDivergence = ADLagrangianStressDivergence<GradientOperatorCartesian>;
using ADTotalLagrangianStressDivergenceAxisymmetricCylindrical =
    ADLagrangianStressDivergence<GradientOperatorAxisymmetricCylindrical>;
using ADTotalLagrangianStressDivergenceCentrosymmetricSpherical =
    ADLagrangianStressDivergence<GradientOperatorCentrosymmetricSpherical>;
using ADUpdatedLagrangianStressDivergence =
    ADLagrangianStressDivergence<GradientOperatorCartesian, true>;
using ADTotalLagrangianWeakPlaneStress =
    ADLagrangianStressDivergence<GradientOperatorCartesian, false, true>;

/// The first displacement component also assembles the macroscopic constraints.
class ADHomogenizedTotalLagrangianStressDivergence
  : public HomogenizationInterface<ADTotalLagrangianStressDivergence>
{
public:
  static InputParameters validParams();
  ADHomogenizedTotalLagrangianStressDivergence(const InputParameters & parameters);

protected:
  ADReal computeScalarQpResidual() override;
  const ADMaterialProperty<RankTwoTensor> & _gradient;
};
