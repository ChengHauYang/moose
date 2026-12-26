//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "CrystalPlasticityStateVarRateComponent.h"

/**
 * Phenomenological constitutive model state variable evolution rate component userobject class.
 */
template <bool is_ad>
class CrystalPlasticityStateVarRateComponentGSSTempl
  : public CrystalPlasticityStateVarRateComponentTempl<is_ad>
{
  using Base = CrystalPlasticityStateVarRateComponentTempl<is_ad>;

public:
  static InputParameters validParams();

  CrystalPlasticityStateVarRateComponentGSSTempl(const InputParameters & parameters);

  virtual bool calcStateVariableEvolutionRateComponent(unsigned int qp,
                                                       std::vector<GenericReal<is_ad>> & val) const;

protected:
  const GenericMaterialProperty<std::vector<Real>, is_ad> & _mat_prop_slip_rate;
  const GenericMaterialProperty<std::vector<Real>, is_ad> & _mat_prop_state_var;

  /// The hardening parameters in this class are read from .i file. The user can override to read from file.
  FileName _slip_sys_hard_prop_file_name;

  std::vector<Real> _hprops;

  using Base::_name;
  using Base::_variable_size;
};

using CrystalPlasticityStateVarRateComponentGSS =
    CrystalPlasticityStateVarRateComponentGSSTempl<false>;
using ADCrystalPlasticityStateVarRateComponentGSS =
    CrystalPlasticityStateVarRateComponentGSSTempl<true>;
