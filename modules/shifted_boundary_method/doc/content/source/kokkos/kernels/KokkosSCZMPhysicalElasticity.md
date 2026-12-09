# KokkosSCZMPhysicalElasticity

!syntax description /Kernels/KokkosSCZMPhysicalElasticity

This Kokkos kernel evaluates the plane-strain virtual work and tangent defined by [SCZMPhysicalElasticity.md]. It reads fixed grain-cell mean shape gradients from the integration mesh. Both execution paths use the same material-point equations. Device execution requires a MOOSE build with the corresponding Kokkos backend.

!syntax parameters /Kernels/KokkosSCZMPhysicalElasticity

!syntax inputs /Kernels/KokkosSCZMPhysicalElasticity

!syntax children /Kernels/KokkosSCZMPhysicalElasticity
