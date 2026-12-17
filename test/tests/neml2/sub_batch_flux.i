# Two species c, each diffusing with its own anisotropic tensor, as one array variable. NEML2 returns
# one flux vector p per species and its derivative, one 3 x 3 block per species (see
# models/sub_batch_flux.i). Each species is also solved as a standard variable with
# AnisotropicDiffusion and the same tensor; the differences must vanish.

[Mesh]
  [gmg]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
  []
[]

[NEML2]
  eager = true
  input = 'models/sub_batch_flux.i'
  load = 'models/sub_batch_blocks.py'
  [all]
    model = 'model'
    device = 'cpu'
    derivatives = 'p u'
  []
[]

[Materials]
  [gradient]
    type = ArrayGradientMaterial
    variable = c
    property = u
  []
[]

[Variables]
  [c]
    components = 2
  []
  [c0]
  []
  [c1]
  []
[]

[Kernels]
  [c]
    type = ArraySiteFluxDivergence
    variable = c
    flux = p
    flux_derivative = 'dp/du'
  []
  [c_source]
    type = ArrayBodyForce
    variable = c
    function = 'source0 source1'
  []
  [c0]
    type = AnisotropicDiffusion
    variable = c0
    tensor_coeff = '1 0.3 0 0.2 1 0 0 0.1 1'
  []
  [c0_source]
    type = BodyForce
    variable = c0
    function = source0
  []
  [c1]
    type = AnisotropicDiffusion
    variable = c1
    tensor_coeff = '2 0.6 0 0.1 0.5 0 0.2 0 0.5'
  []
  [c1_source]
    type = BodyForce
    variable = c1
    function = source1
  []
[]

[Functions]
  [source0]
    type = ParsedFunction
    expression = '1+x+2*y'
  []
  [source1]
    type = ParsedFunction
    expression = '2-y'
  []
[]

[BCs]
  [c]
    type = ArrayDirichletBC
    variable = c
    boundary = 'left bottom'
    values = '0 1'
  []
  [c0]
    type = DirichletBC
    variable = c0
    boundary = 'left bottom'
    value = 0
  []
  [c1]
    type = DirichletBC
    variable = c1
    boundary = 'left bottom'
    value = 1
  []
[]

[AuxVariables]
  [w]
    initial_condition = 1
  []
  [c_0]
  []
  [c_1]
  []
[]

[AuxKernels]
  [c_0]
    type = ArrayVariableComponent
    variable = c_0
    array_variable = c
    component = 0
  []
  [c_1]
    type = ArrayVariableComponent
    variable = c_1
    array_variable = c
    component = 1
  []
[]

[Postprocessors]
  [c0_max]
    type = NodalExtremeValue
    variable = c0
  []
  [c1_max]
    type = NodalExtremeValue
    variable = c1
  []
  [difference0]
    type = ElementL2Difference
    variable = c0
    other_variable = c_0
  []
  [difference1]
    type = ElementL2Difference
    variable = c1
    other_variable = c_1
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
  nl_rel_tol = 1e-12
[]

[Outputs]
  [out]
    type = CSV
    execute_on = FINAL
  []
[]
