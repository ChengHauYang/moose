//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ComputeEigenstrainBase.h"

/**
 * ComputeCrystalPlasticityEigenstrainBase is the base class for computing eigenstrain tensors in
 * crystal plasticity models
 */
template <bool is_ad>
class ComputeCrystalPlasticityEigenstrainBaseTempl : public ComputeEigenstrainBaseTempl<is_ad>
{
  using Base = ComputeEigenstrainBaseTempl<is_ad>;

public:
  static InputParameters validParams();

  ComputeCrystalPlasticityEigenstrainBaseTempl(const InputParameters & parameters);

  /// Sets the value of the global variable _qp for inheriting classes
  void setQp(const unsigned int & qp);

  /// Sets the value of the _substep_dt for inheriting classes
  void setSubstepDt(const Real & substep_dt);

  /// We need to set initial values for deforamtion gradients too
  virtual void initQpStatefulProperties() override;

  const GenericRankTwoTensor<is_ad> getDeformationGradientInverse() const;
  const GenericRankTwoTensor<is_ad> getDeformationGradient() const;

  ///@{ Retained as empty methods to avoid a warning from Material.C in framework. These methods are unused in all inheriting classes and should not be overwritten.
  virtual void resetQpProperties() final {}
  virtual void resetProperties() final {}
  ///@}

protected:
  /// Compute the deformation gradient and store in _deformation_gradient
  virtual void computeQpDeformationGradient() = 0;

  ///Compute the eigenstrain and store in _eigenstrain
  void computeQpEigenstrain() override;

  ///Material property name for the deformation gradient tensor
  std::string _deformation_gradient_name;

  ///Stores the deformation gradient
  GenericMaterialProperty<RankTwoTensor, is_ad> & _deformation_gradient;
  const MaterialProperty<RankTwoTensor> & _deformation_gradient_old;

  /// Substepping time step value used within the inheriting crystal plasticity eigenstrain calculations
  Real _substep_dt;

  /**
   * Crystal rotation in the original, or reference, configuration as defined by
   * Euler angle arguments in the ComputeElasticityTensor classes
   */
  const MaterialProperty<RankTwoTensor> & _crysrot;

  using Base::_base_name;
  using Base::_eigenstrain;
  using Base::_qp;
};

using ComputeCrystalPlasticityEigenstrainBase = ComputeCrystalPlasticityEigenstrainBaseTempl<false>;
using ADComputeCrystalPlasticityEigenstrainBase =
    ComputeCrystalPlasticityEigenstrainBaseTempl<true>;
