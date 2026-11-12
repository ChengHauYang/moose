# MaterialRealEigenVectorAux

!syntax description /AuxKernels/MaterialRealEigenVectorAux

The material property and the array auxiliary variable must have the same number of entries. An
elemental (`MONOMIAL`) variable stores the property at its quadrature points as a projection onto
the variable's basis, as for the other material auxiliary kernels.

## Example Input File Syntax

!listing test/tests/neml2/sub_batch.i block=AuxKernels

!syntax parameters /AuxKernels/MaterialRealEigenVectorAux

!syntax inputs /AuxKernels/MaterialRealEigenVectorAux

!syntax children /AuxKernels/MaterialRealEigenVectorAux
