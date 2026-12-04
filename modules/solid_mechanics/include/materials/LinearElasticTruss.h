//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "TrussMaterial.h"

template <bool is_ad>
class LinearElasticTrussTempl : public TrussMaterialTempl<is_ad>
{
public:
  static InputParameters validParams();

  LinearElasticTrussTempl(const InputParameters & parameters);

protected:
  virtual void computeQpStrain() override;
  virtual void computeQpStress() override;

  usingMaterialMembers;

private:
  const GenericVariableValue<is_ad> & _T;

  const Real _T0;
  const Real _thermal_expansion_coeff;

};

using LinearElasticTruss = LinearElasticTrussTempl<false>;
using ADLinearElasticTruss = LinearElasticTrussTempl<true>;
