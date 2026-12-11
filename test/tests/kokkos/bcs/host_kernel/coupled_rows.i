# Both host equations contribute to a nonlinear, coupled Kokkos BC row. With a
# one-dimensional partition, only one rank owns the right boundary node.
[Mesh]
  type = GeneratedMesh
  dim = 1
  nx = 4
[]
[Variables]
  [u]
    initial_condition = 1
  []
  [v]
    initial_condition = 2
  []
[]
[Kernels]
  [diff_u]
    type = Diffusion
    variable = u
  []
  [react_u]
    type = Reaction
    variable = u
  []
  [diff_v]
    type = Diffusion
    variable = v
  []
  [react_v]
    type = Reaction
    variable = v
  []
[]
[BCs]
  [left_u]
    type = DirichletBC
    variable = u
    boundary = left
    value = 1
  []
  [left_v]
    type = DirichletBC
    variable = v
    boundary = left
    value = 2
  []
  [right_u]
    type = KokkosCoupledDirichletBC
    variable = u
    v = v
    boundary = right
    value = 9
  []
[]
[Preconditioning]
  [full]
    type = SMP
    full = true
  []
[]
[Executioner]
  type = Steady
  solve_type = NEWTON
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]
