# Host kernel on the rows of a Kokkos nodal BC. The BC rows of the Jacobian must be replaced by the
# BC, not accumulated with the kernel contribution.

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 4
  ny = 4
[]

[Variables]
  [u]
  []
[]

[Kernels]
  [diff]
    type = Diffusion
    variable = u
  []
  [react]
    type = Reaction
    variable = u
  []
  [force]
    type = BodyForce
    variable = u
    value = 1
  []
[]

[BCs]
  [left]
    type = KokkosDirichletBC
    variable = u
    boundary = left
    value = 1
  []
  [right]
    type = KokkosDirichletBC
    variable = u
    boundary = right
    value = 2
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Outputs]
[]
