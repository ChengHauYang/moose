//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputePFFractureStressBase.h"

template <bool is_ad>
InputParameters
ComputePFFractureStressBaseTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addRequiredCoupledVar("c", "Name of damage variable");
  params.addParam<bool>(
      "use_current_history_variable", false, "Use the current value of the history variable.");
  params.addParam<bool>("use_snes_vi_solver",
                        false,
                        "Use PETSc's SNES variational inequalities solver to enforce damage "
                        "irreversibility condition and restrict damage value <= 1.");
  params.addParam<MaterialPropertyName>("barrier_energy",
                                        "Name of material property for fracture energy barrier.");
  params.addParam<MaterialPropertyName>(
      "E_name", "elastic_energy", "Name of material property for elastic energy");
  params.addParam<MaterialPropertyName>(
      "D_name", "degradation", "Name of material property for energetic degradation function.");
  params.addParam<MaterialPropertyName>(
      "I_name", "indicator", "Name of material property for damage indicator function.");
  params.addParam<MaterialPropertyName>(
      "F_name",
      "local_fracture_energy",
      "Name of material property for local fracture energy function.");
  return params;
}

template <bool is_ad>
ComputePFFractureStressBaseTempl<is_ad>::ComputePFFractureStressBaseTempl(
    const InputParameters & parameters)
  : Base(parameters),
    _elasticity_tensor_name(_base_name + "elasticity_tensor"),
    _elasticity_tensor(this->template getGenericMaterialPropertyByName<RankFourTensor, is_ad>(
        _elasticity_tensor_name)),
    _c(this->template coupledGenericValue<is_ad>("c")),
    _l(this->template getGenericMaterialProperty<Real, is_ad>("l")),
    _gc(this->template getGenericMaterialProperty<Real, is_ad>("gc_prop")),
    _pressure(this->template getDefaultMaterialProperty<Real, is_ad>("fracture_pressure")),
    _use_current_hist(this->template getParam<bool>("use_current_history_variable")),
    _use_snes_vi_solver(this->template getParam<bool>("use_snes_vi_solver")),
    _H(this->template declareGenericProperty<Real, is_ad>("hist")),
    _H_old(this->template getMaterialPropertyOld<Real>("hist")),
    _barrier(this->template getDefaultMaterialProperty<Real, is_ad>("barrier_energy")),
    _E(this->template declareGenericProperty<Real, is_ad>(
        this->template getParam<MaterialPropertyName>("E_name"))),
    _dEdc(this->template declarePropertyDerivative<Real, is_ad>(
        this->template getParam<MaterialPropertyName>("E_name"), this->coupledName("c", 0))),
    _d2Ed2c(this->template declarePropertyDerivative<Real, is_ad>(
        this->template getParam<MaterialPropertyName>("E_name"),
        this->coupledName("c", 0),
        this->coupledName("c", 0))),
    _dstress_dc(this->template declarePropertyDerivative<RankTwoTensor, is_ad>(
        _base_name + "stress", this->coupledName("c", 0))),
    _d2Fdcdstrain(this->template declareGenericProperty<RankTwoTensor, is_ad>("d2Fdcdstrain")),
    _D(this->template getGenericMaterialProperty<Real, is_ad>("D_name")),
    _dDdc(this->template getMaterialPropertyDerivative<Real, is_ad>("D_name",
                                                                    this->coupledName("c", 0))),
    _d2Dd2c(this->template getMaterialPropertyDerivative<Real, is_ad>(
        "D_name", this->coupledName("c", 0), this->coupledName("c", 0))),
    _I(this->template getDefaultMaterialProperty<Real, is_ad>("I_name")),
    _dIdc(this->template getMaterialPropertyDerivative<Real, is_ad>("I_name",
                                                                    this->coupledName("c", 0))),
    _d2Id2c(this->template getMaterialPropertyDerivative<Real, is_ad>(
        "I_name", this->coupledName("c", 0), this->coupledName("c", 0)))
{
}

template <bool is_ad>
void
ComputePFFractureStressBaseTempl<is_ad>::initQpStatefulProperties()
{
  _H[_qp] = 0.0;
}

template class ComputePFFractureStressBaseTempl<false>;
template class ComputePFFractureStressBaseTempl<true>;
