# Array variables u (a vector at each of two sites, 6 components) and w (a scalar at each site, 2
# components), each with a source from a NEML2 model that couples values within a site only (see
# models/sub_batch_blocks.i):
#   -20 div grad u - p(u, w) = 0,   -20 div grad w - m(u, w) = 0
# dp/du, dp/dw and dm/du are BlockDiagonalMatrix properties with square and rectangular blocks.

[Mesh]
  [gmg]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 2
  []
[]

[NEML2]
  eager = true
  input = 'models/sub_batch_blocks.i'
  load = 'models/sub_batch_blocks.py'
  [all]
    model = 'model'
    device = 'cpu'
    derivatives = 'p u; p w; m u; m w'
  []
[]

[Materials]
  [diffusivity]
    type = GenericConstantArray
    prop_name = 'diffusivity_u'
    prop_value = '20 20 20 20 20 20'
  []
  [diffusivity_w]
    type = GenericConstantArray
    prop_name = 'diffusivity_w'
    prop_value = '20 20'
  []
[]

[Variables]
  [u]
    components = 6
  []
  [w]
    components = 2
  []
[]

[ICs]
  [u]
    type = ArrayFunctionIC
    variable = u
    function = '1+x 2+y 1.5+x*y 0.5+y 1-x 1+x*y'
  []
  [w]
    type = ArrayFunctionIC
    variable = w
    function = '0.1+0.2*x 0.3*y'
  []
[]

[Kernels]
  [u_diffusion]
    type = ArrayDiffusion
    variable = u
    diffusion_coefficient = diffusivity_u
  []
  [u_source]
    type = ArrayMaterialPropertySource
    variable = u
    source = p
    source_derivative = 'dp/du'
    w = w
    source_array_derivatives = 'dp/dw'
  []
  [w_diffusion]
    type = ArrayDiffusion
    variable = w
    diffusion_coefficient = diffusivity_w
  []
  [w_source]
    type = ArrayMaterialPropertySource
    variable = w
    source = m
    source_derivative = 'dm/dw'
    w = u
    source_array_derivatives = 'dm/du'
  []
[]

[BCs]
  [u_left]
    type = ArrayDirichletBC
    variable = u
    boundary = left
    values = '1 2 1.5 0.5 1 1'
  []
  [w_left]
    type = ArrayDirichletBC
    variable = w
    boundary = left
    values = '0.1 0'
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
[]
