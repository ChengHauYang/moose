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

/**
 * Source term -s for an array variable u, with s a RealEigenVector material property. The
 * Jacobian comes from material properties holding ds/du, either a RealEigenVector (each component
 * depends only on the same component of u) or a RealEigenMatrix (components coupled), and ds/dv
 * (RealEigenVector) for each coupled standard variable v.
 */
class ArrayMaterialPropertySource : public ArrayKernel
{
public:
  static InputParameters validParams();

  ArrayMaterialPropertySource(const InputParameters & parameters);

protected:
  virtual void computeQpResidual(RealEigenVector & residual) override;
  virtual RealEigenVector computeQpJacobian() override;
  virtual RealEigenMatrix computeQpOffDiagJacobian(const MooseVariableFEBase & jvar) override;

  /// The source
  const MaterialProperty<RealEigenVector> & _source;

  /// ds/du as a vector (component-wise) or a matrix (components coupled); exactly one is set
  const MaterialProperty<RealEigenVector> * const _dsource_du_vector;
  const MaterialProperty<RealEigenMatrix> * const _dsource_du_matrix;

  /// Coupled standard variable numbers and ds/dv for each
  std::vector<unsigned int> _v_vars;
  std::vector<const MaterialProperty<RealEigenVector> *> _dsource_dv;
};
