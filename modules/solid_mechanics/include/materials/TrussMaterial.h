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

// Forward Declarations

template <bool is_ad>
class TrussMaterialTempl : public Material
{
public:
  static InputParameters validParams();

  TrussMaterialTempl(const InputParameters & parameters);

protected:
  virtual void initQpStatefulProperties() override;
  virtual void computeProperties() override;

  virtual void computeQpStrain() = 0;
  virtual void computeQpStress() = 0;

  std::vector<MooseVariable *> _disp_var;

  /// Base name of the material system
  const std::string _base_name;

  /// Number of displacement variables
  unsigned int _ndisp;
  const GenericVariableValue<is_ad> & _youngs_modulus;

  GenericMaterialProperty<Real, is_ad> & _total_stretch;
  GenericMaterialProperty<Real, is_ad> & _elastic_stretch;
  GenericMaterialProperty<Real, is_ad> & _axial_stress;
  GenericMaterialProperty<Real, is_ad> & _e_over_l;
  GenericMaterialProperty<RealVectorValue, is_ad> & _current_direction;

  Real _origin_length;
  GenericReal<is_ad> _current_length;

  /// AD nodal displacement values requested before the threaded element loop
  std::vector<const ADVariableValue *> _ad_disp_dof_values;
};

using TrussMaterial = TrussMaterialTempl<false>;
using ADTrussMaterial = TrussMaterialTempl<true>;
