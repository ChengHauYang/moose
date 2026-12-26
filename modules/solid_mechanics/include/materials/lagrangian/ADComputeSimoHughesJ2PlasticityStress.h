//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADComputeLagrangianStress.h"
#include "GuaranteeConsumer.h"
#include "ElasticityTensorTools.h"
#include "SingleVariableReturnMappingSolution.h"
#include "Function.h"
#include "DerivativeMaterialInterface.h"

/* This class implements the Simo-Hughes style J2 plasticity */
class ADComputeSimoHughesJ2PlasticityStress
  : public DerivativeMaterialInterface<ADComputeLagrangianStressBase>,
    public ADSingleVariableReturnMappingSolution
{
public:
  static InputParameters validParams();

  ADComputeSimoHughesJ2PlasticityStress(const InputParameters & parameters);

  virtual void initialSetup() override;

protected:
  virtual void initQpStatefulProperties() override;

  ADRankTwoTensor computeCauchyStress() override;

  /// @{ The return mapping residual and derivative
  virtual Real computeReferenceResidual(const ADReal & effective_trial_stress,
                                        const ADReal & scalar) override;
  virtual ADReal computeResidual(const ADReal & effective_trial_stress,
                                 const ADReal & scalar) override;
  virtual ADReal computeDerivative(const ADReal & effective_trial_stress,
                                   const ADReal & scalar) override;
  /// @}

  const MaterialPropertyName _elasticity_tensor_name;
  const ADMaterialProperty<RankFourTensor> & _elasticity_tensor;

  const MaterialProperty<RankTwoTensor> & _F_old;
  const std::string _ep_name;
  ADMaterialProperty<Real> & _ep;
  const MaterialProperty<Real> & _ep_old;
  ADMaterialProperty<RankTwoTensor> & _be;
  const MaterialProperty<RankTwoTensor> & _be_old;
  ADMaterialProperty<RankTwoTensor> & _Np;

  MaterialBase * _flow_stress_material;
  const std::string _flow_stress_name;
  const ADMaterialProperty<Real> & _H;
  const ADMaterialProperty<Real> & _dH;

  const ADMaterialProperty<RankTwoTensor> & _inv_df;
};
