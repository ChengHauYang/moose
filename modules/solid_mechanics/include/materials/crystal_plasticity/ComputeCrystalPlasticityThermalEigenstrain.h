//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ComputeCrystalPlasticityEigenstrainBase.h"
#include "DerivativeMaterialInterface.h"

/**
 * ComputeCrystalPlasticityThermalEigenstrain computes an eigenstrain for thermal expansion
 * with a constant thermal expansion coefficient.
 * The formulations for thermal deformation gradient and thermal eigenstrain are as follows:
 *    \dot{Fth} * Fth^{-1} = \dot{_temperature} * _thermal_expansion_coefficients;
 *    thermal_eigenstrain = 0.5 * (Fth^{T} * Fth - I)
 */
template <bool is_ad>
class ComputeCrystalPlasticityThermalEigenstrainTempl
  : public DerivativeMaterialInterface<ComputeCrystalPlasticityEigenstrainBaseTempl<is_ad>>
{
  using Base = DerivativeMaterialInterface<ComputeCrystalPlasticityEigenstrainBaseTempl<is_ad>>;

public:
  static InputParameters validParams();

  ComputeCrystalPlasticityThermalEigenstrainTempl(const InputParameters & parameters);

protected:
  ///Compute the deformation gradient due to thermal expansion
  virtual void computeQpDeformationGradient() override;

  ///Temperature variable value
  const GenericVariableValue<is_ad> & _temperature;
  const VariableValue & _temperature_old;

  ///Stores the derivative of the deforamtion gradient w.r.t temperature
  MaterialProperty<RankTwoTensor> * _ddeformation_gradient_dT;

  ///The thermal expansion coefficient that is definted in the cartesian coordinate
  const RankTwoTensor _thermal_expansion_coefficients;

  ///Stores the thermal expansion coefficient w.r.t. the lattice symmetry axis
  GenericMaterialProperty<RankTwoTensor, is_ad> & _lattice_thermal_expansion_coefficients;

  using Base::_crysrot;
  using Base::_deformation_gradient;
  using Base::_deformation_gradient_name;
  using Base::_deformation_gradient_old;
  using Base::_dt;
  using Base::_eigenstrain_name;
  using Base::_qp;
  using Base::_substep_dt;
};

using ComputeCrystalPlasticityThermalEigenstrain =
    ComputeCrystalPlasticityThermalEigenstrainTempl<false>;
using ADComputeCrystalPlasticityThermalEigenstrain =
    ComputeCrystalPlasticityThermalEigenstrainTempl<true>;
