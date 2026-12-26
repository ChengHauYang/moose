//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputeHomogenizedLagrangianStrain.h"

registerMooseObject("SolidMechanicsApp", ComputeHomogenizedLagrangianStrain);
registerMooseObject("SolidMechanicsApp", ADComputeHomogenizedLagrangianStrain);

template <bool is_ad>
InputParameters
ComputeHomogenizedLagrangianStrainTempl<is_ad>::validParams()
{
  InputParameters params = HomogenizationInterface<Material>::validParams();
  params.addClassDescription("Calculate eigenstrain-like contribution from the homogenization "
                             "strain used to satisfy the homogenization constraints.");
  params.addParam<std::string>("base_name", "Material property base name");
  params.addParam<MaterialPropertyName>("homogenization_gradient_name",
                                        "homogenization_gradient",
                                        "Name of the constant gradient field");
  params.addRequiredCoupledVar("macro_gradient",
                               "Scalar field defining the "
                               "macro gradient");
  return params;
}

template <bool is_ad>
ComputeHomogenizedLagrangianStrainTempl<is_ad>::ComputeHomogenizedLagrangianStrainTempl(
    const InputParameters & parameters)
  : HomogenizationInterface<Material>(parameters),
    _base_name(this->isParamValid("base_name")
                   ? this->template getParam<std::string>("base_name") + "_"
                   : ""),
    _macro_gradient(coupledGenericScalarValue<is_ad>("macro_gradient")),
    _homogenization_contribution(this->template declareGenericProperty<RankTwoTensor, is_ad>(
        _base_name + "homogenization_gradient_name"))
{
}

template <bool is_ad>
void
ComputeHomogenizedLagrangianStrainTempl<is_ad>::computeQpProperties()
{
  _homogenization_contribution[_qp].zero();
  unsigned int count = 0;
  for (const auto & [indices, constraint] : cmap())
  {
    const auto [i, j] = indices;
    _homogenization_contribution[_qp](i, j) = _macro_gradient[count++];
  }
}

template class ComputeHomogenizedLagrangianStrainTempl<false>;
template class ComputeHomogenizedLagrangianStrainTempl<true>;
