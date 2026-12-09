# SCZMPhysicalAssembly

!syntax description /UserObjects/SCZMPhysicalAssembly

`SCZMPhysicalAssembly` integrates bulk and cohesive virtual work on a fixed physical
partition using grainwise first-order Lagrange displacement fields in 2D plane strain
or 3D. libMesh evaluates the background basis and its physical gradient at each
supplied quadrature point. The assembler applies the grainwise constraints and
assembles directly to the independent master DOFs. Integration subcells supply the
physical quadrature. Coincident master nodes in different grains carry distinct DOFs.

Small strain uses an elastic bulk law and a normal/tangential cohesive spring.
Finite strain uses a compressible neo-Hookean or NEML2 bulk law, the polar rotation
of the average of the two raw interface deformation gradients for the cohesive
frame, and Nanson's formula for deformed area. The optional volumetric projection
uses one weighted mean gradient per physical grain-cell intersection. With an
affine TRI3 or TET4 the gradient is constant on each parent, so this averaging
leaves it unchanged.

## Reference geometry

Supply a master mesh plus a `geometry` file. The generators under
`test/tests/physical_hex8` provide Cartesian HEX8 and unfitted TRI3/TET4 examples.
A geometry producer supplies the physical clipping, positive quadrature weights and
extension stencils. The file uses the following sequence.

1. `SCZM_PHYSICAL_V1 dimension nmasters nparents`.
2. One line per master in ordinal order with `grain x y z`. The grain ID is the
   master mesh subdomain ID and coordinates match the master mesh coordinates.
3. One line per background parent with its libMesh element type and vertex
   coordinates in libMesh order. Two-dimensional geometries lie in the XY plane.
4. For each patch, a header with `grain other_grain minus_parent plus_parent nqp nx ny nz`.
   Use zero for `other_grain` on a bulk patch. The two parent IDs can coincide for an
   interface cutting a single background cell. Each physical grain–cell intersection
   contributes one bulk patch. The normal on an interface points from the first to
   the second grain.
5. For each patch side, one line with the number of masters followed by their ordinals,
   then one row of extension coefficients per parent vertex. Shared vertices within one
   grain carry the same constraint, and the rows reproduce affine displacements.
6. For each quadrature point of the patch, `x y z weight` gives its physical reference
   position and physical area or volume weight. Repeat steps 4–6 for each patch, then end
   the file with `END`.

Parent and master ordinals start at zero. The test scripts regenerate quadrature
for the current schema. The format describes integration independently of the
master mesh partition, and the fixed reference data are shared by both execution paths.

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

!syntax parameters /UserObjects/SCZMPhysicalAssembly

!syntax inputs /UserObjects/SCZMPhysicalAssembly

!syntax children /UserObjects/SCZMPhysicalAssembly
