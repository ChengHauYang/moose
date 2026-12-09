geometry = physical.dat
master_mesh = masters.msh
finite = true
project = true
device = false

[Mesh]
  type = FileMesh
  file = ${master_mesh}
[]
[Variables]
  [ux]
  []
  [uy]
  []
  [uz]
  []
[]
[Problem]
  kernel_coverage_check = OFF
[]
[UserObjects]
  [physical]
    type = SCZMPhysicalAssembly
    geometry = ${geometry}
    displacements = 'ux uy uz'
    young_modulus = 10
    poissons_ratio = .45
    normal_stiffness = 12
    tangential_stiffness = 7
    finite_strain = ${finite}
    volumetric_locking_correction = ${project}
    use_kokkos = ${device}
  []
[]
[BCs]
  [lx]
    type = FunctionDirichletBC
    variable = ux
    boundary = 14
    function = 0
  []
  [ly]
    type = FunctionDirichletBC
    variable = uy
    boundary = 14
    function = 0
  []
  [lz]
    type = FunctionDirichletBC
    variable = uz
    boundary = 14
    function = 0
  []
  [rx]
    type = FunctionDirichletBC
    variable = ux
    boundary = 12
    function = .08
  []
  [ry]
    type = FunctionDirichletBC
    variable = uy
    boundary = 12
    function = .03
  []
  [rz]
    type = FunctionDirichletBC
    variable = uz
    boundary = 12
    function = -.02
  []
[]
[Executioner]
  type = Steady
  solve_type = NEWTON
  line_search = none
  nl_rel_tol = 1e-11
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]
[Outputs]
  exodus = true
[]
