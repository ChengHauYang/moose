//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ArraySiteFluxDivergence.h"
#include "VariableSizeMaterialPropertiesInterface.h"

registerMooseObject("MooseTestApp", ArraySiteFluxDivergence);

InputParameters
ArraySiteFluxDivergence::validParams()
{
  InputParameters params = ArrayKernel::validParams();
  params.addClassDescription("-div q_i for each component of an array variable, with one flux "
                             "vector q_i per component given by a material property.");
  params.addRequiredParam<MaterialPropertyName>("flux", "The flux vectors (RealEigenVector)");
  params.addRequiredParam<MaterialPropertyName>(
      "flux_derivative",
      "Derivative of the flux vectors with respect to the gradients (BlockDiagonalMatrix)");
  return params;
}

ArraySiteFluxDivergence::ArraySiteFluxDivergence(const InputParameters & parameters)
  : ArrayKernel(parameters),
    _flux(getMaterialProperty<RealEigenVector>("flux")),
    _dflux_dgrad(getMaterialProperty<BlockDiagonalMatrix>("flux_derivative"))
{
}

void
ArraySiteFluxDivergence::initialSetup()
{
  Moose::checkArrayMaterialPropertySize(*this,
                                        _fe_problem.getMaterialWarehouse(),
                                        blockRestricted() ? blockIDs() : meshBlockIDs(),
                                        "flux",
                                        Moose::dim * _count,
                                        /*is_matrix=*/false);
  Moose::checkArrayMaterialPropertySize(*this,
                                        _fe_problem.getMaterialWarehouse(),
                                        blockRestricted() ? blockIDs() : meshBlockIDs(),
                                        "flux_derivative",
                                        Moose::dim * _count,
                                        /*is_matrix=*/true);
}

void
ArraySiteFluxDivergence::checkSizes() const
{
  // The setup check sees only the full size, and does not see materials without a size interface
  const auto & q = _flux[_qp];
  const auto & dq = _dflux_dgrad[_qp];
  if (q.size() != Moose::dim * _count)
    paramError("flux", "Has ", q.size(), " values; it needs ", Moose::dim * _count, ".");
  if (dq.numBlocks() != _count || dq.blockRows() != Moose::dim || dq.blockCols() != Moose::dim)
    paramError("flux_derivative",
               "Has ",
               dq.numBlocks(),
               " blocks of ",
               dq.blockRows(),
               " x ",
               dq.blockCols(),
               "; it needs ",
               _count,
               " blocks of ",
               Moose::dim,
               " x ",
               Moose::dim,
               ".");
}

void
ArraySiteFluxDivergence::computeQpResidual(RealEigenVector & residual)
{
  if (_i == 0)
    checkSizes();
  const auto flux = siteMajorView(_flux[_qp], _count);
  for (const auto i : make_range(_count))
    for (const auto d : make_range(Moose::dim))
      residual(i) += flux(i, d) * _grad_test[_i][_qp](d);
}

RealEigenVector
ArraySiteFluxDivergence::computeQpJacobian()
{
  if (_i == 0 && _j == 0)
    checkSizes();
  RealEigenVector jacobian = RealEigenVector::Zero(_count);
  for (const auto i : make_range(_count))
  {
    const auto block = _dflux_dgrad[_qp].block(i);
    for (const auto d : make_range(Moose::dim))
      for (const auto e : make_range(Moose::dim))
        jacobian(i) += _grad_test[_i][_qp](d) * block(d, e) * _grad_phi[_j][_qp](e);
  }
  return jacobian;
}
