//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MOOSEToNEML2.h"
#include "NEML2Utils.h"
#include "DomainUserObject.h"

#include "RankTwoTensor.h"
#include "SymmetricRankTwoTensor.h"

#include <set>

/**
 * Gather a MOOSE quantity for insertion into the NEML2 model.
 *
 * In addition to gathering data in element interiors, this object can gather data on boundaries
 * and interfaces (see the 'interface_boundaries' parameter inherited from DomainUserObject). On
 * interfaces, data is gathered from both the element side and the neighboring element side.
 */
template <typename T, unsigned int state>
class MOOSEQuantityToNEML2 : public MOOSEToNEML2, public DomainUserObject
{
public:
  /// Gathers on elements, boundaries and interfaces only
  bool executesOnInternalSides() const override { return false; }

  static InputParameters validParams();

  MOOSEQuantityToNEML2(const InputParameters & params);

#ifndef NEML2_ENABLED
  void initialize() override {}
  void executeOnElement() override {}
  void executeOnBoundary() override {}
  void executeOnInterface() override {}
  void finalize() override {}
  void threadJoin(const UserObject &) override {}
#else
  void initialize() override;
  void executeOnElement() override;
  void executeOnBoundary() override;
  void executeOnInterface() override;
  void finalize() override {}
  void threadJoin(const UserObject &) override;

  at::Tensor gatheredData() const override;

protected:
  using ElemSide = std::tuple<dof_id_type, unsigned int>;

  /// Where to read the per-quadrature-point data from
  enum class DataSource
  {
    Elem,         ///< element interior
    ElemSide,     ///< current element side (face)
    NeighborSide, ///< neighboring element side (on internal/interface sides)
    Interface     ///< interface material data
  };

  void checkMaterialProperty(const std::string & name, const unsigned int prop_state) override;

  /// Whether this gathers a sub-batched NEML2 input, from an array variable or material property
  static constexpr bool is_eigen_vector = std::is_same_v<T, RealEigenVector>;

  /// The value at a quadrature point, by reference where copying it would allocate
  using QpValue = std::conditional_t<is_eigen_vector, const T &, T>;
  QpValue qpData(unsigned int, DataSource) const;

  /// Append the value at a quadrature point to the buffer
  void gatherQp(unsigned int qp, DataSource source);

  /// Set or check the number of values per quadrature point of a sub-batched input
  void checkEntrySize(std::size_t size);

  /// MOOSE quantity type to read from
  const NEML2Utils::MOOSEIOType _type;

  /// Whether element-interior quadrature points contribute to the batch.
  const bool _volume;

  /// When true, read material properties from Moose::INTERFACE_MATERIAL_DATA.
  const bool _from_interface_material;

  /// Whether this object gathers data from any side domain.
  const bool _has_side;

  /// Whether this object gathers data from internal interfaces.
  const bool _has_interface;

  ///@{
  /// candidate MOOSE quantities to read data from
  const VariableValue * _var_scalar = nullptr;
  const VariableValue * _var_scalar_old = nullptr;
  const Function * _func = nullptr;
  const MaterialProperty<T> * _mat_prop = nullptr;
  const MaterialProperty<T> * _mat_prop_old = nullptr;
  const VariableValue * _var = nullptr;
  const VariableValue * _var_old = nullptr;
  ///@}

  ///@{
  /// candidate MOOSE quantities to read side/neighbor data from (for boundary/interface gathering)
  const MaterialProperty<T> * _face_mat_prop = nullptr;
  const MaterialProperty<T> * _face_mat_prop_old = nullptr;
  const MaterialProperty<T> * _neighbor_mat_prop = nullptr;
  const MaterialProperty<T> * _neighbor_mat_prop_old = nullptr;
  const MaterialProperty<T> * _interface_mat_prop = nullptr;
  const MaterialProperty<T> * _interface_mat_prop_old = nullptr;
  const VariableValue * _var_neighbor = nullptr;
  const VariableValue * _var_neighbor_old = nullptr;
  ///@}

  ///@{
  /// candidate array variable values, for a sub-batched NEML2 input (T = RealEigenVector)
  const ArrayVariableValue * _array_var = nullptr;
  const ArrayVariableValue * _array_var_old = nullptr;
  const ArrayVariableValue * _array_var_neighbor = nullptr;
  const ArrayVariableValue * _array_var_neighbor_old = nullptr;
  ///@}

  /// Whether the gathered data should be batched
  bool _batched = false;

  /// Intermediate data buffer, filled during the element loop. The values of a sub-batched input are
  /// stored one quadrature point after the other, so that NEML2 can read the buffer directly.
  std::conditional_t<is_eigen_vector, std::vector<Real>, std::vector<T>> _buffer;

  ///@{
  /// For a sub-batched input: number of values per quadrature point (0 = not known yet), number of
  /// quadrature points gathered, and those whose property MOOSE has not sized yet, which are not in
  /// the buffer
  std::size_t _entry_size = 0;
  std::size_t _n_entries = 0;
  std::vector<std::size_t> _unsized_entries;
  ///@}

  /// Element-side keys already gathered in this iteration
  std::set<ElemSide> _visited_elem_sides;
#endif
};

#define defineMOOSEQuantityToNEML2(T)                                                              \
  using MOOSE##T##ToNEML2 = MOOSEQuantityToNEML2<T, 0>;                                            \
  using MOOSEOld##T##ToNEML2 = MOOSEQuantityToNEML2<T, 1>
defineMOOSEQuantityToNEML2(Real);
defineMOOSEQuantityToNEML2(RankTwoTensor);
defineMOOSEQuantityToNEML2(SymmetricRankTwoTensor);
defineMOOSEQuantityToNEML2(RealVectorValue);
// Sub-batched NEML2 variable: (*sub_batch, *base) flattened row-major per quadrature point
defineMOOSEQuantityToNEML2(RealEigenVector);
#undef defineMOOSEQuantityToNEML2
