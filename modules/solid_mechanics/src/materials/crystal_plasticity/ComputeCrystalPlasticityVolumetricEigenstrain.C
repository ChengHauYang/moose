//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputeCrystalPlasticityVolumetricEigenstrain.h"

registerMooseObject("SolidMechanicsApp", ComputeCrystalPlasticityVolumetricEigenstrain);
registerMooseObject("SolidMechanicsApp", ADComputeCrystalPlasticityVolumetricEigenstrain);

template <bool is_ad>
InputParameters
ComputeCrystalPlasticityVolumetricEigenstrainTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addClassDescription("Computes the deformation gradient from the volumetric eigenstrain "
                             "due to spherical voids in a crystal plasticity simulation");
  params.addRequiredParam<MaterialPropertyName>(
      "spherical_void_number_density",
      "The material property name of the number density of the spherical voids, in 1/mm^3.");
  params.addRequiredParam<MaterialPropertyName>(
      "mean_spherical_void_radius",
      "The material property name for the mean radius value, in mm, for the spherical voids");

  return params;
}

template <bool is_ad>
ComputeCrystalPlasticityVolumetricEigenstrainTempl<
    is_ad>::ComputeCrystalPlasticityVolumetricEigenstrainTempl(const InputParameters & parameters)
  : Base(parameters),
    _void_density(
        this->template getGenericMaterialProperty<Real, is_ad>("spherical_void_number_density")),
    _void_density_old(this->template getMaterialPropertyOld<Real>("spherical_void_number_density")),
    _void_radius(
        this->template getGenericMaterialProperty<Real, is_ad>("mean_spherical_void_radius")),
    _void_radius_old(this->template getMaterialPropertyOld<Real>("mean_spherical_void_radius")),
    _equivalent_linear_change(
        this->template declareGenericProperty<Real, is_ad>("equivalent_linear_change"))
{
}

template <bool is_ad>
void
ComputeCrystalPlasticityVolumetricEigenstrainTempl<is_ad>::computeQpDeformationGradient()
{
  // check that the values of the radius and the density are both positive
  if (_void_radius[_qp] < 0.0)
    mooseException("A negative mean spherical void radius value, ",
                   _void_radius[_qp],
                   ", has been provided; this value is "
                   "non-physical and violates the assumptions of this eigenstrain class");
  if (_void_density[_qp] < 0.0)
    mooseException(
        "A negative, non-physical spherical void number density has been provided: ",
        _void_density[_qp],
        ". This value is non-physical and violates the assumptions of this eigenstrain class");

  // compute the linear component of the current and old volume due to the voids
  _equivalent_linear_change[_qp] =
      computeLinearComponentVolume(_void_radius[_qp], _void_density[_qp]);
  GenericReal<is_ad> previous_linear =
      computeLinearComponentVolume(_void_radius_old[_qp], _void_density_old[_qp]);

  const GenericReal<is_ad> linear_increment = _equivalent_linear_change[_qp] - previous_linear;

  // scale by the ratio of the substep to full time step for consistency
  // in cases where substepping is used
  GenericRankTwoTensor<is_ad> eigenstrain =
      GenericRankTwoTensor<is_ad>::Identity() * linear_increment * _substep_dt / _dt;

  // Rotate the eigenstrain for the crystal deformation gradient with Euler angles
  GenericRankTwoTensor<is_ad> residual_equivalent_volumetric_expansion_increment =
      GenericRankTwoTensor<is_ad>::Identity() -
      eigenstrain.rotated(GenericRankTwoTensor<is_ad>(_crysrot[_qp]));

  _deformation_gradient[_qp] =
      residual_equivalent_volumetric_expansion_increment.inverse() * _deformation_gradient_old[_qp];
}

template <bool is_ad>
GenericReal<is_ad>
ComputeCrystalPlasticityVolumetricEigenstrainTempl<is_ad>::computeLinearComponentVolume(
    const GenericReal<is_ad> & radius, const GenericReal<is_ad> & density)
{
  using std::cbrt;
  // Old densities can be negative before the first temperature update, so use a real cube root.
  if constexpr (is_ad)
  {
    // Keep the radius derivative at zero radius. At zero density the density derivative is
    // singular, so use zero sensitivity for the void-free state.
    if (density == 0.0)
      return 0.0;
    return radius * cbrt(4.0 * libMesh::pi * density / 3.0);
  }
  else
    return cbrt(4.0 * libMesh::pi * Utility::pow<3>(radius) * density / 3.0);
}

template class ComputeCrystalPlasticityVolumetricEigenstrainTempl<false>;
template class ComputeCrystalPlasticityVolumetricEigenstrainTempl<true>;
