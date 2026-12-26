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
#include "GuaranteeConsumer.h"
#include "RankTwoTensor.h"
#include "RankFourTensor.h"
#include "SymmetricRankTwoTensor.h"

/// Common Cauchy to first Piola-Kirchhoff conversion on the unstabilized configuration.
class ADComputeLagrangianStressBase : public Material, public GuaranteeConsumer
{
public:
  static InputParameters validParams();
  ADComputeLagrangianStressBase(const InputParameters & parameters);
  void initialSetup() override;

protected:
  void initQpStatefulProperties() override;
  void computeQpProperties() override;
  virtual ADRankTwoTensor computeCauchyStress() = 0;

  const std::string _base_name;
  bool _large_kinematics;
  const ADMaterialProperty<RankTwoTensor> & _F;
  const ADMaterialProperty<RankTwoTensor> & _F_ust;
  ADMaterialProperty<RankTwoTensor> & _cauchy_stress;
  ADMaterialProperty<RankTwoTensor> & _pk1_stress;
};

/// Push a constitutive second Piola-Kirchhoff stress forward using the stabilized gradient.
class ADComputeLagrangianStressPK2 : public ADComputeLagrangianStressBase
{
public:
  ADComputeLagrangianStressPK2(const InputParameters & parameters);

protected:
  ADRankTwoTensor computeCauchyStress() override;
  virtual ADRankTwoTensor computePK2Stress(const ADRankTwoTensor & strain) = 0;
  ADMaterialProperty<RankTwoTensor> & _E;
  ADMaterialProperty<RankTwoTensor> & _pk2;
};

/// Integrate the objective rate of the engineering stress increment.
class ADComputeLagrangianObjectiveStress : public ADComputeLagrangianStressBase
{
public:
  static InputParameters validParams();
  ADComputeLagrangianObjectiveStress(const InputParameters & parameters);

protected:
  void initQpStatefulProperties() override;
  ADRankTwoTensor computeCauchyStress() override;
  virtual ADRankTwoTensor computeSmallStress() = 0;
  ADMaterialProperty<RankTwoTensor> & _small_stress;
  const MaterialProperty<RankTwoTensor> & _small_old;
  const MaterialProperty<RankTwoTensor> & _cauchy_old;
  const ADMaterialProperty<RankTwoTensor> & _dL;
  const ADMaterialProperty<RankTwoTensor> & _dw;
  const ADMaterialProperty<RankTwoTensor> & _inv_df;
  const MooseEnum _rate;
  const bool _passthrough;
  const ADMaterialProperty<RankTwoTensor> * const _rotation;
  const MaterialProperty<RankTwoTensor> * const _rotation_old;
};

/// Compute AD St. Venant-Kirchhoff stress.
class ADComputeStVenantKirchhoffStress : public ADComputeLagrangianStressPK2
{
public:
  static InputParameters validParams();
  ADComputeStVenantKirchhoffStress(const InputParameters & parameters);
  void initialSetup() override;

protected:
  ADRankTwoTensor computePK2Stress(const ADRankTwoTensor & strain) override;
  const ADMaterialProperty<RankFourTensor> & _C;
};

/// Compute AD compressible neo-Hookean stress.
class ADComputeNeoHookeanStress : public ADComputeLagrangianStressPK2
{
public:
  static InputParameters validParams();
  ADComputeNeoHookeanStress(const InputParameters & parameters);

protected:
  ADRankTwoTensor computePK2Stress(const ADRankTwoTensor & strain) override;
  const ADMaterialProperty<Real> & _lambda;
  const ADMaterialProperty<Real> & _mu;
};

/// Compute the AD objective response of a linear elastic material.
class ADComputeLagrangianLinearElasticStress : public ADComputeLagrangianObjectiveStress
{
public:
  static InputParameters validParams();
  ADComputeLagrangianLinearElasticStress(const InputParameters & parameters);

protected:
  ADRankTwoTensor computeSmallStress() override;
  const ADMaterialProperty<RankFourTensor> & _C;
  const ADMaterialProperty<RankTwoTensor> & _strain;
};

/// Compute the AD hypoelastic St. Venant-Kirchhoff response.
class ADComputeHypoelasticStVenantKirchhoffStress : public ADComputeLagrangianObjectiveStress
{
public:
  static InputParameters validParams();
  ADComputeHypoelasticStVenantKirchhoffStress(const InputParameters & parameters);

protected:
  ADRankTwoTensor computeSmallStress() override;
  const ADMaterialProperty<RankFourTensor> & _C;
  const ADMaterialProperty<RankTwoTensor> & _increment;
};

/// Transform the supplied AD custom cauchy stress for Lagrangian force balance.
class ADComputeLagrangianCauchyCustomStress : public ADComputeLagrangianStressBase
{
public:
  static InputParameters validParams();
  ADComputeLagrangianCauchyCustomStress(const InputParameters & parameters);

protected:
  ADRankTwoTensor computeCauchyStress() override;
  const ADMaterialProperty<RankTwoTensor> & _input;
};

/// Transform the supplied AD custom small stress for Lagrangian force balance.
class ADComputeLagrangianObjectiveCustomStress : public ADComputeLagrangianObjectiveStress
{
public:
  static InputParameters validParams();
  ADComputeLagrangianObjectiveCustomStress(const InputParameters & parameters);

protected:
  ADRankTwoTensor computeSmallStress() override;
  const ADMaterialProperty<RankTwoTensor> & _input;
};

/// Transform the supplied AD custom small stress for Lagrangian force balance.
class ADComputeLagrangianObjectiveCustomSymmetricStress : public ADComputeLagrangianObjectiveStress
{
public:
  static InputParameters validParams();
  ADComputeLagrangianObjectiveCustomSymmetricStress(const InputParameters & parameters);

protected:
  ADRankTwoTensor computeSmallStress() override;
  const ADMaterialProperty<SymmetricRankTwoTensor> & _input;
};

/// Transform the supplied AD custom pk2 stress for Lagrangian force balance.
class ADComputeLagrangianStressCustomPK2 : public ADComputeLagrangianStressPK2
{
public:
  static InputParameters validParams();
  ADComputeLagrangianStressCustomPK2(const InputParameters & parameters);
  void initialSetup() override;

protected:
  ADRankTwoTensor computePK2Stress(const ADRankTwoTensor &) override;
  const ADMaterialProperty<RankTwoTensor> & _input;
};

/// Transform the supplied AD input stress for Lagrangian force balance.
class ADComputeLagrangianWrappedStress : public ADComputeLagrangianObjectiveStress
{
public:
  static InputParameters validParams();
  ADComputeLagrangianWrappedStress(const InputParameters & parameters);

protected:
  ADRankTwoTensor computeSmallStress() override;
  const ADMaterialProperty<RankTwoTensor> & _input;
};
