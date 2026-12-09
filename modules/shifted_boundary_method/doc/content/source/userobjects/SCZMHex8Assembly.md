# SCZMHex8Assembly

!syntax description /UserObjects/SCZMHex8Assembly

`SCZMHex8Assembly` integrates on a fixed, physical partition of a unit reference cube.
The replicated master mesh carries three first-order Lagrange displacement variables on Cartesian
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
Use a fixed, replicated reference master mesh with the same partition throughout a solve.

!syntax parameters /UserObjects/SCZMHex8Assembly

!syntax inputs /UserObjects/SCZMHex8Assembly

!syntax children /UserObjects/SCZMHex8Assembly
