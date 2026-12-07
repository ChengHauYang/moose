# Merged after sczm_tl_fbar_kokkos.i, this input moves the last element column into block 2, which
# does not touch the shifted cohesive zone, and assembles it with the standard formulation while
# the blocks adjacent to the interface keep F-bar.

[Mesh]
  [remote_block]
    type = ParsedSubdomainMeshGenerator
    input = right_block
    combinatorial_geometry = 'x > 1.5'
    block_id = 2
  []
  [break]
    input = remote_block
    block_pairs = '0 1'
  []
[]

[Kernels]
  [stress_x]
    block = '0 1'
  []
  [stress_y]
    block = '0 1'
  []
  [stress_z]
    block = '0 1'
  []
  [remote_x]
    type = KokkosTotalLagrangianStressDivergence
    variable = ux
    component = 0
    displacements = 'ux uy uz'
    stabilize_strain = false
    block = 2
  []
  [remote_y]
    type = KokkosTotalLagrangianStressDivergence
    variable = uy
    component = 1
    displacements = 'ux uy uz'
    stabilize_strain = false
    block = 2
  []
  [remote_z]
    type = KokkosTotalLagrangianStressDivergence
    variable = uz
    component = 2
    displacements = 'ux uy uz'
    stabilize_strain = false
    block = 2
  []
[]
