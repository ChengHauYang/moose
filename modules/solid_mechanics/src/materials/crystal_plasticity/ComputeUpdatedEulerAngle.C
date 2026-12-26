//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputeUpdatedEulerAngle.h"

registerMooseObject("SolidMechanicsApp", ComputeUpdatedEulerAngle);
registerMooseObject("SolidMechanicsApp", ADComputeUpdatedEulerAngle);

template <bool is_ad>
InputParameters
ComputeUpdatedEulerAngleTempl<is_ad>::validParams()
{
  InputParameters params = Material::validParams();
  params.addClassDescription(
      "This class computes the updated Euler angle for crystal plasticity simulations. This needs "
      "to be used together with the  ComputeMultipleCrystalPlasticityStress class, where the "
      "updated rotation material property is computed. ");
  params.addParam<bool>(
      "degree_to_radian", false, "Whether to convert euler angles from degree to radian.");
  return params;
}

template <bool is_ad>
ComputeUpdatedEulerAngleTempl<is_ad>::ComputeUpdatedEulerAngleTempl(
    const InputParameters & parameters)
  : Material(parameters),
    _updated_rotation(
        this->template getGenericMaterialProperty<RankTwoTensor, is_ad>("updated_rotation")),
    _updated_euler_angle(
        this->template declareGenericProperty<RealVectorValue, is_ad>("updated_Euler_angle")),
    _degree_to_radian(this->template getParam<bool>("degree_to_radian"))
{
}

template <bool is_ad>
void
ComputeUpdatedEulerAngleTempl<is_ad>::initQpStatefulProperties()
{
  _updated_euler_angle[_qp].zero();
}

template <bool is_ad>
void
ComputeUpdatedEulerAngleTempl<is_ad>::computeQpProperties()
{
  using std::sqrt;
  const auto & R = _updated_rotation[_qp];
  const auto rotation = MetaPhysicL::raw_value(R);
  RealVectorValue angles;
  computeEulerAngleFromRotationMatrix(rotation, angles);
  auto & result = _updated_euler_angle[_qp];
  result = angles;
  if constexpr (is_ad)
  {
    // Differentiate the Bunge angles directly in terms of R, keeping the quaternion
    // convention at the poles where the two azimuths are not independently defined.
    const Real sin2 = Utility::pow<2>(rotation(0, 2)) + Utility::pow<2>(rotation(1, 2));
    if (sin2 <= libMesh::TOLERANCE * libMesh::TOLERANCE)
      return;
    const auto dR = R - rotation;
    const Real scale = _degree_to_radian ? 1.0 : 180.0 / libMesh::pi;
    result(0) += scale * (rotation(0, 2) * dR(1, 2) - rotation(1, 2) * dR(0, 2)) / sin2;
    result(1) -= scale * dR(2, 2) / sqrt(sin2);
    result(2) += scale * (rotation(2, 1) * dR(2, 0) - rotation(2, 0) * dR(2, 1)) / sin2;
  }
}

template <bool is_ad>
void
ComputeUpdatedEulerAngleTempl<is_ad>::computeEulerAngleFromRotationMatrix(
    const RankTwoTensor & rot, RealVectorValue & euler_angle)
{
  // transform RankTwoTensor to Eigen::Matrix
  Eigen::Matrix<Real, 3, 3> rot_mat;

  for (unsigned int i = 0; i < 3; ++i)
    for (unsigned int j = 0; j < 3; ++j)
      rot_mat(i, j) = rot(i, j);

  // compute Quaternion from rotation matrix
  Eigen::Quaternion<Real> q(rot_mat);
  // construct Euler angle from Quaternion
  EulerAngles ea(q);
  // convert EulerAngles to RealVectorValue
  euler_angle = (RealVectorValue)ea;

  if (_degree_to_radian)
    euler_angle *= libMesh::pi / 180.0;
}

template class ComputeUpdatedEulerAngleTempl<false>;
template class ComputeUpdatedEulerAngleTempl<true>;
