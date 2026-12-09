# SCZMHex8Assembly

!syntax description /UserObjects/SCZMHex8Assembly

`SCZMHex8Assembly` integrates on a fixed, physical partition of a unit reference cube.
The master mesh carries three first-order Lagrange displacement variables on Cartesian
HEX8 elements. Coincident master nodes in different grains have distinct node IDs.
Each grain has one extension stencil at a shared Cartesian vertex. The geometry file records
the eight stencils for a grain and cell, the physical quadrature coordinates and positive
reference weights. Cohesive patches supply two stencils and a unit reference normal
from the first grain to the second. The test geometry generator is
`test/tests/physical_hex8/prepare_hex8.py`.

The assembler evaluates the eight trilinear basis functions and their physical gradients
at each quadrature point and applies the extension matrix once. Displacements at the
vertices of integration tetrahedra introduce no unknowns. The normal and both traces are
evaluated at the same physical reference point. Small strain uses an elastic bulk law and
a normal/tangential cohesive spring. Finite strain uses a compressible neo-Hookean
bulk law, the polar rotation of the mean of the two raw deformation gradients for the
spring frame, and Nanson's formula for deformed area. The optional volumetric projection
uses one weighted mean gradient per physical grain-cell intersection.

A patch belongs to the MPI rank owning its first master. The assembler gathers the required
master values, integrates one patch contribution, and assembles the coupled master rows and
columns through MOOSE. The Kokkos path keeps reference stencils on the execution device.
The current PETSc insertion path stages the accumulated patch arrays in host memory.
The master mesh may be replicated or distributed. Geometry preprocessing currently reads the
complete reference partition on each rank. A compact index map identifies remote masters even
outside the default element ghost layer. Checkpoint recovery requires the same reference geometry,
quadrature ordering and MPI partition.

## Finite-strain crystal plasticity

Supply `crystal_model` to evaluate the multiplicative NEML2 crystal model in physical bulk
quadrature batches. Each point has two accepted values of the plastic deformation gradient and
the scalar slip hardening. Each new increment reconstructs the previous update from the accepted
displacement. Line search trials and rejected increments share the same accepted history.

For constitutive input $\Phi$, the model returns the elastic intermediate stress $S_e$ and the
updated $F_p$. The work-conjugate stress is $P=\Phi B S_e B^T$, where $B=F_p^{-1}$. The compiled
model must export derivatives of both `neml2_stress` and `plastic_deformation_gradient` with
respect to `deformation_gradient`. This object expects that specific material contract.

For the volumetric correction, $M$ is the physical grain-cell mean of $F$ and
$\Phi=(\det M/\det F)^{1/3}F$. The point contributes $P:D\Phi[w]$ to virtual work.
Its derivative includes both $D\Phi[w]:A:D\Phi[v]$ and $P:D^2\Phi[w,v]$, with
$A=\partial P/\partial\Phi$ at fixed accepted history. The second term differentiates only
the kinematics. Both raw one-sided $F$ values continue to determine the cohesive midplane.

The Kokkos path gathers the projected deformation gradient into the execution-space buffer and
shares it with Torch. Contiguous nominal stress and tangent tensors remain on that device when
the constitutive and assembly devices match. Accepted history is available to the MOOSE
checkpoint writer. PETSc patch insertion currently uses host staging.

See `test/tests/physical_hex8/crystal.i` for two loaded increments with distinct grain
orientations and `test/tests/physical_hex8/nearly_incompressible.i` for the projected elastic
load ramp at Poisson ratio 0.4995.

!syntax parameters /UserObjects/SCZMHex8Assembly

!syntax inputs /UserObjects/SCZMHex8Assembly

!syntax children /UserObjects/SCZMHex8Assembly
