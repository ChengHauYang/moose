//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ArrayKernel.h"
#include "BlockDiagonalMatrix.h"

/**
 * -div q_i for each component u_i of an array variable, with one flux vector q_i per component that
 * depends on the gradient of the same component.
 *
 * It is an example of a kernel that uses a block-diagonal derivative without forming the full
 * matrix: each 3 x 3 block dq_i/d(grad u_i) contributes one number to the diagonal Jacobian.
 */
class ArraySiteFluxDivergence : public ArrayKernel
{
public:
  static InputParameters validParams();

  ArraySiteFluxDivergence(const InputParameters & parameters);

protected:
  virtual void initialSetup() override;
  virtual void computeQpResidual(RealEigenVector & residual) override;
  virtual RealEigenVector computeQpJacobian() override;

  /// Check the flux and the block layout of its derivative at the current quadrature point
  void checkSizes() const;

  /// The flux vectors, all three components of q_0, then of q_1, and so on
  const MaterialProperty<RealEigenVector> & _flux;

  /// One block dq_i/d(grad u_i) per component
  const MaterialProperty<BlockDiagonalMatrix> & _dflux_dgrad;
};
