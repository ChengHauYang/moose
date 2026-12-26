//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ComputeLagrangianStrainBase.h"

/// AD kinematics on the reference mesh. Old deformation gradients and strains are fixed.
template <class G, bool plane_stress = false>
class ADComputeLagrangianStrainBase : public Material, public G, public GuaranteeProvider
{
public:
  static InputParameters validParams();
  ADComputeLagrangianStrainBase(const InputParameters & parameters);
  void initialSetup() override;

protected:
  void initQpStatefulProperties() override;
  void computeProperties() override;
  void computeQpProperties() override;
  using KinematicApproximation = typename ComputeLagrangianStrainBase<G>::KinematicApproximation;
  using FBarMode = typename ComputeLagrangianStrainBase<G>::FBarMode;
  const unsigned int _ndisp;
  std::vector<const ADVariableValue *> _disp;
  std::vector<const ADVariableGradient *> _grad_disp;
  std::vector<const VariableValue *> _disp_old;
  std::vector<const VariableGradient *> _grad_disp_old;
  const std::string _base_name;
  const bool _large_kinematics;
  const bool _stabilize_strain;
  const FBarMode _F_bar_mode;
  const bool _publish_rotation_increment;
  const Real _alpha;
  const KinematicApproximation _kinematic_approximation;
  std::vector<MaterialPropertyName> _eigenstrain_names;
  std::vector<const ADMaterialProperty<RankTwoTensor> *> _eigenstrains;
  std::vector<const MaterialProperty<RankTwoTensor> *> _eigenstrains_old;
  ADMaterialProperty<RankTwoTensor> & _total_strain;
  const MaterialProperty<RankTwoTensor> & _total_strain_old;
  ADMaterialProperty<RankTwoTensor> & _mechanical_strain;
  const MaterialProperty<RankTwoTensor> & _mechanical_strain_old;
  ADMaterialProperty<RankTwoTensor> & _rotated_mechanical_strain;
  const MaterialProperty<RankTwoTensor> & _rotated_mechanical_strain_old;
  ADMaterialProperty<RankTwoTensor> & _strain_increment;
  ADMaterialProperty<RankTwoTensor> & _deformation_gradient_increment;
  ADMaterialProperty<RankTwoTensor> & _vorticity_increment;
  ADMaterialProperty<RankTwoTensor> & _F_ust;
  const MaterialProperty<RankTwoTensor> & _F_ust_old;
  ADMaterialProperty<RankTwoTensor> & _F_actual;
  ADMaterialProperty<RankTwoTensor> & _F_avg;
  ADMaterialProperty<RankTwoTensor> & _F;
  const MaterialProperty<RankTwoTensor> & _F_old;
  ADMaterialProperty<RankTwoTensor> & _F_inv;
  ADMaterialProperty<RankTwoTensor> & _f_inv;
  ADMaterialProperty<RankTwoTensor> & _F_ust_inv;
  ADMaterialProperty<Real> & _F_ust_det;
  ADMaterialProperty<RankTwoTensor> & _rotation;
  ADMaterialProperty<RankTwoTensor> & _stretch;
  std::vector<MaterialPropertyName> _homogenization_gradient_names;
  std::vector<const ADMaterialProperty<RankTwoTensor> *> _homogenization_contributions;
  ADMaterialProperty<RankTwoTensor> & _rotation_increment;
  const ADVariableValue * const _out_of_plane_strain;
};
using ADComputeLagrangianStrain = ADComputeLagrangianStrainBase<GradientOperatorCartesian>;
using ADComputeLagrangianStrainAxisymmetricCylindrical =
    ADComputeLagrangianStrainBase<GradientOperatorAxisymmetricCylindrical>;
using ADComputeLagrangianStrainCentrosymmetricSpherical =
    ADComputeLagrangianStrainBase<GradientOperatorCentrosymmetricSpherical>;
using ADComputeLagrangianWPSStrain = ADComputeLagrangianStrainBase<GradientOperatorCartesian, true>;
