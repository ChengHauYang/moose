//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputeCosseratIncrementalSmallStrain.h"

// MOOSE includes
#include "PermutationTensor.h"

#include "libmesh/quadrature.h"

registerMooseObject("SolidMechanicsApp", ComputeCosseratIncrementalSmallStrain);
registerMooseObject("SolidMechanicsApp", ADComputeCosseratIncrementalSmallStrain);

template <bool is_ad>
InputParameters
ComputeCosseratIncrementalSmallStrainTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addClassDescription("Compute incremental small Cosserat strains");
  params.addRequiredCoupledVar("Cosserat_rotations", "The 3 Cosserat rotation variables");
  return params;
}

template <bool is_ad>
ComputeCosseratIncrementalSmallStrainTempl<is_ad>::ComputeCosseratIncrementalSmallStrainTempl(
    const InputParameters & parameters)
  : Base(parameters),
    _ad_deformation_gradient(is_ad ? &this->template declareADProperty<RankTwoTensor>(
                                         this->_base_name + "deformation_gradient")
                                   : nullptr),
    _curvature(this->template declareGenericProperty<RankTwoTensor, is_ad>("curvature")),
    _nrots(this->coupledComponents("Cosserat_rotations")),
    _wc(this->template coupledGenericValues<is_ad>("Cosserat_rotations")),
    _wc_old(this->coupledValuesOld("Cosserat_rotations")),
    _grad_wc(this->template coupledGenericGradients<is_ad>("Cosserat_rotations")),
    _grad_wc_old(this->coupledGradientsOld("Cosserat_rotations")),
    _curvature_old(this->template getMaterialPropertyOld<RankTwoTensor>("curvature")),
    _curvature_increment(
        this->template declareGenericProperty<RankTwoTensor, is_ad>("curvature_increment"))
{
  if (_nrots != 3)
    mooseError("ComputeCosseratSmallStrain: This Material is only defined for 3-dimensional "
               "simulations so 3 Cosserat rotation variables are needed");
}

template <bool is_ad>
void
ComputeCosseratIncrementalSmallStrainTempl<is_ad>::initQpStatefulProperties()
{
  Base::initQpStatefulProperties();

  if constexpr (is_ad)
    (*_ad_deformation_gradient)[_qp].setToIdentity();
  _curvature[_qp].zero();
}

template <bool is_ad>
void
ComputeCosseratIncrementalSmallStrainTempl<is_ad>::computeQpProperties()
{
  auto strain = GenericRankTwoTensor<is_ad>::initializeFromRows(
      (*_grad_disp[0])[_qp], (*_grad_disp[1])[_qp], (*_grad_disp[2])[_qp]);
  auto strain_old = RankTwoTensor::initializeFromRows(
      (*_grad_disp_old[0])[_qp], (*_grad_disp_old[1])[_qp], (*_grad_disp_old[2])[_qp]);
  GenericRealVectorValue<is_ad> wc_vector((*_wc[0])[_qp], (*_wc[1])[_qp], (*_wc[2])[_qp]);
  RealVectorValue wc_vector_old((*_wc_old[0])[_qp], (*_wc_old[1])[_qp], (*_wc_old[2])[_qp]);

  for (const auto i : make_range(Moose::dim))
    for (const auto j : make_range(Moose::dim))
      for (const auto k : make_range(Moose::dim))
      {
        strain(i, j) += PermutationTensor::eps(i, j, k) * wc_vector(k);
        strain_old(i, j) += PermutationTensor::eps(i, j, k) * wc_vector_old(k);
      }

  const auto total_strain_increment = strain - strain_old;

  // Gauss point deformation gradient
  strain.addIa(1.0);
  if constexpr (is_ad)
    (*_ad_deformation_gradient)[_qp] = strain;
  else
    this->_deformation_gradient[_qp] = strain;

  _strain_increment[_qp] = total_strain_increment;

  // Remove the eigenstrain increment
  this->subtractEigenstrainIncrementFromStrain(_strain_increment[_qp]);

  _strain_rate[_qp] = _strain_increment[_qp] / _dt;

  _total_strain[_qp] = _total_strain_old[_qp] + total_strain_increment;
  _mechanical_strain[_qp] = _mechanical_strain_old[_qp] + _strain_increment[_qp];

  auto curv = GenericRankTwoTensor<is_ad>::initializeFromRows(
      (*_grad_wc[0])[_qp], (*_grad_wc[1])[_qp], (*_grad_wc[2])[_qp]);
  auto curv_old = RankTwoTensor::initializeFromRows(
      (*_grad_wc_old[0])[_qp], (*_grad_wc_old[1])[_qp], (*_grad_wc_old[2])[_qp]);
  _curvature_increment[_qp] = curv - curv_old;
  _curvature[_qp] = _curvature_old[_qp] + _curvature_increment[_qp];

  // incremental small strain does not include rotation
  _rotation_increment[_qp].setToIdentity();
}

template class ComputeCosseratIncrementalSmallStrainTempl<false>;
template class ComputeCosseratIncrementalSmallStrainTempl<true>;
