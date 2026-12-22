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
 * Source term -s for an array variable u, with s a RealEigenVector material property. The
 * Jacobian comes from material properties holding
 *  - ds/du: a RealEigenVector (each component depends only on the same component of u), a
 *    BlockDiagonalMatrix (components coupled within each site) or a RealEigenMatrix (all components
 *    coupled),
 *  - ds/dv (RealEigenVector) for each coupled standard variable v,
 *  - ds/dw (BlockDiagonalMatrix or RealEigenMatrix) for each coupled array variable w.
 *
 * It is an example of a kernel that uses block-diagonal derivatives: it requests them by type.
 */
class ArrayMaterialPropertySource : public ArrayKernel
{
public:
  static InputParameters validParams();

  ArrayMaterialPropertySource(const InputParameters & parameters);

protected:
  virtual void initialSetup() override;
  virtual void computeQpResidual(RealEigenVector & residual) override;
  virtual RealEigenVector computeQpJacobian() override;
  virtual RealEigenMatrix computeQpOffDiagJacobian(const MooseVariableFEBase & jvar) override;

  /// The source
  const MaterialProperty<RealEigenVector> & _source;

  /// A derivative with respect to an array variable; exactly one form is set
  struct Derivative
  {
    const MaterialProperty<RealEigenVector> * vector = nullptr;
    const MaterialProperty<BlockDiagonalMatrix> * blocks = nullptr;
    const MaterialProperty<RealEigenMatrix> * matrix = nullptr;
  };
  Derivative getDerivative(const MaterialPropertyName & name);

  /// Error if \p v does not have one value per component
  void checkSize(const RealEigenVector & v, const std::string & what) const;

  /// The full matrix of \p d at the current quadrature point, which must have \p cols columns
  RealEigenMatrix dense(const Derivative & d, unsigned int cols) const;

  /// ds/du
  const Derivative _dsource_du;

  /// Coupled standard variable numbers and ds/dv for each
  std::vector<unsigned int> _v_vars;
  std::vector<const MaterialProperty<RealEigenVector> *> _dsource_dv;

  /// Coupled array variable numbers and ds/dw for each
  std::vector<unsigned int> _w_vars;
  std::vector<Derivative> _dsource_dw;
};
