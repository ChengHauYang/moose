//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "CrystalPlasticitySlipRate.h"
#include "RankTwoTensor.h"

/**
 * Phenomenological constitutive model slip rate userobject class.
 */
template <bool is_ad>
class CrystalPlasticitySlipRateGSSTempl : public CrystalPlasticitySlipRateTempl<is_ad>
{
  using Base = CrystalPlasticitySlipRateTempl<is_ad>;

public:
  static InputParameters validParams();

  CrystalPlasticitySlipRateGSSTempl(const InputParameters & parameters);

  virtual bool calcSlipRate(unsigned int qp, Real dt, std::vector<GenericReal<is_ad>> & val) const;
  virtual bool
  calcSlipRateDerivative(unsigned int qp, Real /*dt*/, std::vector<GenericReal<is_ad>> & val) const;
  virtual void calcFlowDirection(unsigned int qp,
                                 std::vector<RankTwoTensor> & flow_direction) const;

protected:
  virtual void readFileFlowRateParams();
  virtual void getFlowRateParams();

  const GenericMaterialProperty<std::vector<Real>, is_ad> & _mat_prop_state_var;

  const GenericMaterialProperty<RankTwoTensor, is_ad> & _pk2;

  DenseVector<Real> _a0;
  DenseVector<Real> _xm;

  const MaterialProperty<std::vector<RankTwoTensor>> & _flow_direction;

  using Base::_crysrot;
  using Base::_flowprops;
  using Base::_mo;
  using Base::_name;
  using Base::_no;
  using Base::_num_slip_sys_flowrate_props;
  using Base::_slip_incr_tol;
  using Base::_slip_sys_flow_prop_file_name;
  using Base::_variable_size;
};

using CrystalPlasticitySlipRateGSS = CrystalPlasticitySlipRateGSSTempl<false>;
using ADCrystalPlasticitySlipRateGSS = CrystalPlasticitySlipRateGSSTempl<true>;
