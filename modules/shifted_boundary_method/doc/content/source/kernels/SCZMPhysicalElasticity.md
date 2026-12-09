# SCZMPhysicalElasticity

!syntax description /Kernels/SCZMPhysicalElasticity

This kernel integrates plane-strain elastic virtual work on the physical integration mesh produced by [SCZMPhysicalIntegrationMeshGenerator.md]. Select one displacement component per kernel. The input moduli describe three-dimensional isotropic elasticity.

With [!param](/Kernels/SCZMPhysicalElasticity/large_kinematics) enabled, the energy is compressible neo-Hookean. With [!param](/Kernels/SCZMPhysicalElasticity/volumetric_locking_correction) enabled, small strain uses the grain-cell mean dilatation and finite strain evaluates the energy at $\bar F=(\det\langle F\rangle/\det F)^{1/3}F$, with $F_{33}=1$. Both first and second variations include the variation of the mean gradient. For Cartesian Q1 in two dimensions the physical gradient is affine and its area mean equals its value at the grain-cell centroid. Interface kinematics use the raw physical gradients.

The benchmark uses this object as follows.

!listing modules/shifted_boundary_method/test/tests/physical_sczm/elastic.i block=Kernels/ux1

!syntax parameters /Kernels/SCZMPhysicalElasticity

!syntax inputs /Kernels/SCZMPhysicalElasticity

!syntax children /Kernels/SCZMPhysicalElasticity
