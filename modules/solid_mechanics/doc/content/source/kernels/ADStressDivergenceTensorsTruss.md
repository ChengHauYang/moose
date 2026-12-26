# ADStressDivergenceTensorsTruss

!syntax description /Kernels/ADStressDivergenceTensorsTruss

## Description

`ADStressDivergenceTensorsTruss` assembles the two-node truss force balance from AD axial stress, area, and current direction. It preserves displacement derivatives in the force at both nodes, including cross-component couplings caused by the current truss direction.

Use this kernel with `ADLinearElasticTruss` for the supported displacement-driven linear elastic truss configuration. Its custom two-node assembly does not support `save_in` or `diag_save_in`; use residual vector tags and `TagVectorAux` instead.

!syntax parameters /Kernels/ADStressDivergenceTensorsTruss

!syntax inputs /Kernels/ADStressDivergenceTensorsTruss

!syntax children /Kernels/ADStressDivergenceTensorsTruss
