# Native physical virtual work on constrained TRI6 patches of Cartesian Q1 grain fields.
physical_mesh = physical.msh
background_mesh = roots.msh
strain = SMALL
finite = false
project = false
bulk_kernel = SCZMPhysicalElasticity
spring_material = PureElasticTractionSeparation
dirichlet = DirichletBC
rx = 0.01
ry = 0.00375
grains = '1 2 3'
contacts = 'Block1_Block2 Block1_Block3 Block2_Block3'
[Mesh]
  parallel_type = replicated
  use_displaced_mesh = false
  [physical]
    type = FileMeshGenerator
    file = ${physical_mesh}
  []
  [broken]
    type = BreakMeshByBlockGenerator
    input = physical
  []
  [background]
    type = FileMeshGenerator
    file = ${background_mesh}
  []
  [aggregate]
    type = SCZMPhysicalIntegrationMeshGenerator
    input = broken
    background = background
  []
[]
[GlobalParams]
  displacements = 'ux uy'
[]
[Problem]
  kernel_coverage_check = SKIP_LIST
  kernel_coverage_block_list = sczm_controls
  material_coverage_check = SKIP_LIST
  material_coverage_block_list = sczm_controls
[]
[Variables]
  [ux]
    order = SECOND
  []
  [uy]
    order = SECOND
  []
[]
[Functions]
  [lift_x]
    type = ParsedFunction
    expression = '${rx}*x'
  []
  [lift_y]
    type = ParsedFunction
    expression = '${ry}*x'
  []
[]
[ICs]
  [x]
    type = FunctionIC
    variable = ux
    function = lift_x
  []
  [y]
    type = FunctionIC
    variable = uy
    function = lift_y
  []
[]
[Kernels]
  [ux1]
    type = ${bulk_kernel}
    variable = ux
    component = 0
    block = 1
    shear_modulus = 1.0
    bulk_modulus = 9.6666666666666661
    large_kinematics = ${finite}
    volumetric_locking_correction = ${project}
  []
  [uy1]
    type = ${bulk_kernel}
    variable = uy
    component = 1
    block = 1
    shear_modulus = 1.0
    bulk_modulus = 9.6666666666666661
    large_kinematics = ${finite}
    volumetric_locking_correction = ${project}
  []
  [ux2]
    type = ${bulk_kernel}
    variable = ux
    component = 0
    block = 2
    shear_modulus = 1.65
    bulk_modulus = 15.949999999999998
    large_kinematics = ${finite}
    volumetric_locking_correction = ${project}
  []
  [uy2]
    type = ${bulk_kernel}
    variable = uy
    component = 1
    block = 2
    shear_modulus = 1.65
    bulk_modulus = 15.949999999999998
    large_kinematics = ${finite}
    volumetric_locking_correction = ${project}
  []
  [ux3]
    type = ${bulk_kernel}
    variable = ux
    component = 0
    block = 3
    shear_modulus = 0.78
    bulk_modulus = 7.54
    large_kinematics = ${finite}
    volumetric_locking_correction = ${project}
  []
  [uy3]
    type = ${bulk_kernel}
    variable = uy
    component = 1
    block = 3
    shear_modulus = 0.78
    bulk_modulus = 7.54
    large_kinematics = ${finite}
    volumetric_locking_correction = ${project}
  []
[]
[Physics/SolidMechanics]
  inactive = ShiftedCohesiveZone
[]
[Physics/SolidMechanics/ShiftedCohesiveZone/interfaces]
  use_kokkos = true
  no_shifted = true
  directional_correction = false
  boundary = '${contacts}'
  strain = ${strain}
[]
[Physics/SolidMechanics/CohesiveZone/interfaces]
  boundary = '${contacts}'
  strain = ${strain}
[]
[Materials]
  [spring]
    type = ${spring_material}
    boundary = '${contacts}'
    normal_stiffness = 12
    tangent_stiffness = 12
  []
[]
[BCs]
  [left_x]
    type = ${dirichlet}
    variable = ux
    boundary = sczm_controls_14
    value = 0
  []
  [left_y]
    type = ${dirichlet}
    variable = uy
    boundary = sczm_controls_14
    value = 0
  []
  [right_x]
    type = ${dirichlet}
    variable = ux
    boundary = sczm_controls_12
    value = ${rx}
  []
  [right_y]
    type = ${dirichlet}
    variable = uy
    boundary = sczm_controls_12
    value = ${ry}
  []
[]
[VectorPostprocessors]
  [controls1]
    type = NodalValueSampler
    variable = 'ux uy'
    boundary = sczm_grain_1
    sort_by = id
    execute_on = TIMESTEP_END
  []
  [controls2]
    type = NodalValueSampler
    variable = 'ux uy'
    boundary = sczm_grain_2
    sort_by = id
    execute_on = TIMESTEP_END
  []
  [controls3]
    type = NodalValueSampler
    variable = 'ux uy'
    boundary = sczm_grain_3
    sort_by = id
    execute_on = TIMESTEP_END
  []
[]
[Preconditioning]
  [coupled]
    type = SMP
    full = true
  []
[]
[Executioner]
  type = Steady
  solve_type = NEWTON
  petsc_options_iname = '-pc_type -pc_factor_mat_solver_type'
  petsc_options_value = 'lu mumps'
  line_search = none
  nl_abs_tol = 1e-12
  nl_rel_tol = 1e-11
  [Quadrature]
    order = SIXTH
  []
[]
[Postprocessors]
  [reaction_x]
    type = NodalSum
    variable = force_x
    boundary = sczm_controls_12
    execute_on = TIMESTEP_END
  []
  [reaction_y]
    type = NodalSum
    variable = force_y
    boundary = sczm_controls_12
    execute_on = TIMESTEP_END
  []
  [ux_integral]
    type = ElementIntegralVariablePostprocessor
    variable = ux
    block = '${grains}'
  []
  [uy_integral]
    type = ElementIntegralVariablePostprocessor
    variable = uy
    block = '${grains}'
  []
[]
[Outputs]
  csv = true
[]
[AuxVariables]
  [force_x]
    order = SECOND
  []
  [force_y]
    order = SECOND
  []
[]
[AuxKernels]
  [extract_x]
    type = DebugResidualAux
    variable = force_x
    execute_on = TIMESTEP_END
    debug_variable = ux
    boundary = sczm_controls_12
  []
  [extract_y]
    type = DebugResidualAux
    variable = force_y
    execute_on = TIMESTEP_END
    debug_variable = uy
    boundary = sczm_controls_12
  []
[]
