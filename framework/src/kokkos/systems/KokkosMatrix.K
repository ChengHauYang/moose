//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosMatrix.h"
#include "KokkosFESystem.h"

namespace Moose::Kokkos
{

void
Matrix::create(libMesh::SparseMatrix<PetscScalar> & matrix,
               const System & system,
               std::vector<PetscInt> & coo_i,
               std::vector<PetscInt> & coo_j)
{
  if (_is_alloc && _matrix == &matrix)
    return;

  if (_is_alloc)
    destroy();

  auto petsc_matrix = dynamic_cast<libMesh::PetscMatrix<PetscScalar> *>(&matrix);

  mooseAssert(petsc_matrix, "Kokkos matrix error: provided matrix is not a PetscMatrix.");

  _matrix = &matrix;
  _petsc_matrix = petsc_matrix->mat();

  PetscMemType mtype;
  LibmeshPetscCallQ(MatGetCurrentMemType(_petsc_matrix, &mtype));
  _is_host = PetscMemTypeHost(mtype);

#ifndef MOOSE_ENABLE_KOKKOS_GPU
  if (!_is_host)
    mooseError("PETSc matrices must be on host when Kokkos device capabilities are disabled.");
#endif

  auto & sparsity = system.getSparsity();

  _nr = sparsity.row_ptr.size() - 1;
  _col_idx = sparsity.col_idx;
  _row_ptr = sparsity.row_ptr;

  // MatSetPreallocationCOO() sorts its index arrays in place and biases the row indices while doing
  // so, so it cannot be handed the sparsity arrays themselves: the column indices are read on
  // device by find() for the life of the run, and every matrix tag preallocates from the same
  // sparsity.  Filling the scratch arrays here keeps that cost behind the early return above, which
  // matters because this call is reached on every host-to-device synchronization.
  system.buildCooIndices(coo_i, coo_j);

  LibmeshPetscCallQ(
      MatSetPreallocationCOO(_petsc_matrix, coo_i.size(), coo_i.data(), coo_j.data()));

  if (!_is_host)
    _val.createDevice(_col_idx.size());
  else
    _val.create(_col_idx.size());

  _is_alloc = true;
}

void
Matrix::destroy()
{
  _matrix = nullptr;
  _petsc_matrix = PETSC_NULLPTR;
  _nr = 0;

  _col_idx.destroy();
  _row_ptr.destroy();
  _val.destroy();
  _bc_rows.destroy();
  _bc_offsets.destroy();
  _bc_indices.destroy();
  _bc_columns.destroy();
  _bc_values.destroy();

  _is_host = false;
  _is_alloc = false;
}

void
Matrix::close()
{
  if (_is_host)
    _val.copyToHost();

  LibmeshPetscCallQ(
      MatSetValuesCOO(_petsc_matrix, _is_host ? _val.hostData() : _val.deviceData(), ADD_VALUES));

  ::Kokkos::fence();
}

void
Matrix::prepareNodalBCs(const Array<bool> & dofs)
{
  if (!_bc_offsets.isAlloc())
  {
    PetscInt first, end;
    LibmeshPetscCallQ(MatGetOwnershipRange(_petsc_matrix, &first, &end));
    std::vector<PetscInt> rows, offsets{0}, indices, columns;
    if (dofs.isAlloc())
      for (const auto row : make_range(end - first))
        if (dofs[row])
        {
          rows.push_back(first + row);
          for (const auto i : make_range(_row_ptr[row], _row_ptr[row + 1]))
          {
            indices.push_back(i);
            columns.push_back(_col_idx[i]);
          }
          offsets.push_back(indices.size());
        }

    _bc_rows.create(rows.size());
    _bc_offsets.create(offsets.size());
    _bc_indices.create(indices.size());
    _bc_columns.create(columns.size());
    _bc_values.create(indices.size());
    std::copy(rows.begin(), rows.end(), _bc_rows.hostData());
    std::copy(offsets.begin(), offsets.end(), _bc_offsets.hostData());
    std::copy(indices.begin(), indices.end(), _bc_indices.hostData());
    std::copy(columns.begin(), columns.end(), _bc_columns.hostData());
    _bc_indices.copyToDevice();
  }

  // This is collective even when this rank has no BC rows. Row-only elimination preserves
  // off-diagonal BC couplings and uses the matrix's existing nonzero-pattern policy.
  LibmeshPetscCallQ(
      MatZeroRows(_petsc_matrix, _bc_rows.size(), _bc_rows.hostData(), 0., nullptr, nullptr));
  const auto indices = _bc_indices;
  const auto values = _val;
  ::Kokkos::parallel_for(
      "zero_nodal_bc_values",
      ::Kokkos::RangePolicy<ExecSpace>(0, indices.size()),
      KOKKOS_LAMBDA(const unsigned int i) { values[indices[i]] = 0; });
}

void
Matrix::closeNodalBCs()
{
  const auto indices = _bc_indices;
  const auto values = _val;
  const auto boundary_values = _bc_values;
  ::Kokkos::parallel_for(
      "gather_nodal_bc_values",
      ::Kokkos::RangePolicy<ExecSpace>(0, indices.size()),
      KOKKOS_LAMBDA(const unsigned int i) { boundary_values[i] = values[indices[i]]; });
  _bc_values.copyToHost();

  for (const auto row : make_range(_bc_rows.size()))
  {
    const auto offset = _bc_offsets[row];
    LibmeshPetscCallQ(MatSetValues(_petsc_matrix,
                                   1,
                                   _bc_rows.hostData() + row,
                                   _bc_offsets[row + 1] - offset,
                                   _bc_columns.hostData() + offset,
                                   _bc_values.hostData() + offset,
                                   ADD_VALUES));
  }

  // Host nodal BCs may next eliminate rows and require an assembled matrix.
  LibmeshPetscCallQ(MatAssemblyBegin(_petsc_matrix, MAT_FINAL_ASSEMBLY));
  LibmeshPetscCallQ(MatAssemblyEnd(_petsc_matrix, MAT_FINAL_ASSEMBLY));
}

} // namespace Moose::Kokkos
