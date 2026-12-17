//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "NEML2Utils.h"
#include "NEML2OutputInterface.h"
#include "BlockDiagonalMatrix.h"
#include "Material.h"
#include "SymmetricRankTwoTensor.h"
#include "SymmetricRankFourTensor.h"
#include "VariableSizeMaterialPropertiesInterface.h"

// at::Tensor is available via NEML2Utils.h (which includes ATen) when NEML2 is enabled.

template <typename T>
class NEML2ToMOOSEMaterialProperty : public Material,
                                     public NEML2OutputInterface,
                                     public VariableSizeMaterialPropertiesInterface
{
public:
  static InputParameters validParams();

  NEML2ToMOOSEMaterialProperty(const InputParameters & params);

#ifdef NEML2_ENABLED
  void initialSetup() override;
  void computeProperties() override;

  std::size_t getVectorPropertySize(const MaterialPropertyName & prop_name) const override;
  std::pair<std::size_t, std::size_t>
  getMatrixPropertySize(const MaterialPropertyName & prop_name) const override;

protected:
  void initQpStatefulProperties() override;

  /// Emitted material property
  MaterialProperty<T> & _prop;

  /// Initial condition
  const MaterialProperty<T> * _prop0;

  /// Boundaries where another retriever for this output supplies side values
  const std::vector<BoundaryName> & _evaluated_boundaries;

  /// Whether T holds a sub-batched NEML2 output or derivative
  static constexpr bool is_variable_size = std::is_same_v<T, RealEigenVector> ||
                                           std::is_same_v<T, RealEigenMatrix> ||
                                           std::is_same_v<T, BlockDiagonalMatrix>;

  /// Rows and columns of a sub-batched output (a column of _rows values) or derivative block (see
  /// NEML2DerivativeLayout)
  int64_t _rows = 1;
  int64_t _cols = 1;
  /// Number of blocks of a BlockDiagonalMatrix, each _rows / _sites x _cols
  int64_t _sites = 1;
  /// Number of axes of a sub-batched output or derivative block per batch entry
  int64_t _entry_ndim = 0;

  /// Copy one batch entry from contiguous row-major values
  void copyEntry(const Real * src, T & dest) const;

  /// Set \p v to a zero of the property's size
  void setZero(T & v) const;
#endif
};

#define DefineNEML2ToMOOSEMaterialPropertyAlias(T, alias)                                          \
  using NEML2ToMOOSE##alias##MaterialProperty = NEML2ToMOOSEMaterialProperty<T>

DefineNEML2ToMOOSEMaterialPropertyAlias(Real, Real);
DefineNEML2ToMOOSEMaterialPropertyAlias(SymmetricRankTwoTensor, SymmetricRankTwoTensor);
DefineNEML2ToMOOSEMaterialPropertyAlias(SymmetricRankFourTensor, SymmetricRankFourTensor);
DefineNEML2ToMOOSEMaterialPropertyAlias(RealVectorValue, RealVectorValue);
DefineNEML2ToMOOSEMaterialPropertyAlias(RankTwoTensor, RankTwoTensor);
DefineNEML2ToMOOSEMaterialPropertyAlias(RankFourTensor, RankFourTensor);
// Sub-batched NEML2 output or derivative (see NEML2DerivativeLayout)
DefineNEML2ToMOOSEMaterialPropertyAlias(RealEigenVector, RealEigenVector);
DefineNEML2ToMOOSEMaterialPropertyAlias(RealEigenMatrix, RealEigenMatrix);
DefineNEML2ToMOOSEMaterialPropertyAlias(BlockDiagonalMatrix, BlockDiagonalMatrix);
