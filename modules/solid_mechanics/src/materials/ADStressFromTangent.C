//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ADStressFromTangent.h"
#include "RankTwoTensor.h"
#include "RankFourTensor.h"

registerMooseObject("SolidMechanicsApp", ADStressFromTangent);

InputParameters
ADStressFromTangent::validParams()
{
  auto params = Material::validParams();
  params.addClassDescription(
      "Apply the local stress-strain tangent to the AD small-strain increment.");
  params.addRequiredParam<std::string>("model_base_name",
                                       "Prefix of the non-AD constitutive model");
  params.addParam<std::string>("base_name", "Prefix of the AD strain and stress properties");
  params.suppressParameter<bool>("use_displaced_mesh");
  return params;
}

ADStressFromTangent::ADStressFromTangent(const InputParameters & parameters)
  : Material(parameters),
    _base_name(isParamValid("base_name") ? getParam<std::string>("base_name") + "_" : ""),
    _local_stress(getMaterialPropertyByName<RankTwoTensor>(
        getParam<std::string>("model_base_name") + "_stress")),
    _tangent(getMaterialPropertyByName<RankFourTensor>(getParam<std::string>("model_base_name") +
                                                       "_Jacobian_mult")),
    _local_increment(getMaterialPropertyByName<RankTwoTensor>(
        getParam<std::string>("model_base_name") + "_strain_increment")),
    _increment(getADMaterialPropertyByName<RankTwoTensor>(_base_name + "strain_increment")),
    _rotation(getADMaterialPropertyByName<RankTwoTensor>(_base_name + "rotation_increment")),
    _stress(declareADProperty<RankTwoTensor>(_base_name + "stress"))
{
}

void
ADStressFromTangent::computeQpProperties()
{
  _stress[_qp] = _local_stress[_qp];
  if (!_fe_problem.currentlyComputingJacobian() &&
      !_fe_problem.currentlyComputingResidualAndJacobian())
    return;
  const auto & de = _increment[_qp];
  const auto value = MetaPhysicL::raw_value(de);
  if (!MooseUtils::absoluteFuzzyEqual((value - _local_increment[_qp]).L2norm(), 0.0))
    paramError("model_base_name",
               "The model must use the same strain increment as the AD material.");
  for (const auto i : make_range(Moose::dim))
    for (const auto j : make_range(Moose::dim))
      if (_rotation[_qp](i, j).derivatives().size() || _rotation[_qp](i, j) != Real(i == j))
        paramError("model_base_name", "The strain tangent requires incremental small strain.");
  // Subtraction keeps the converged stress unchanged and passes only the derivative to the tangent.
  _stress[_qp] += _tangent[_qp] * (de - value);
}
