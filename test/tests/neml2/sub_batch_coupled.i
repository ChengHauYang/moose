# A NEML2 model with a sub-batched input fed by a 3-component array variable u and a plain input fed
# by a standard variable v (see models/sub_batch_coupled.i). Each equation takes a source from the
# model and its Jacobian from the model's derivatives, so the finite-difference Jacobian check
# covers every derivative block form:
#   u: -div grad u - p - a = 0,  dp/du one value per component, da/du components coupled,
#                                dp/dv and da/dv one value per component
#   v: -div grad v - c = 0,      dc/du one value per component of u, dc/dv plain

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
  input = 'models/sub_batch_coupled.i'
  [all]
    model = 'model'
    device = 'cpu'
    initialize_outputs = 'w'
    initialize_output_values = 'w0'
    derivatives = 'p u; p v; a u; a v; c u; c v'
  []
[]

[Materials]
  [w0]
    type = GenericConstantArray
    prop_name = 'w0'
    prop_value = '0.1 0.2 0.3'
  []
  [diffusivity]
    type = GenericConstantArray
    prop_name = 'diffusivity'
    prop_value = '1 1 1'
  []
[]

[Variables]
  [u]
    components = 3
  []
  [v]
  []
[]

[ICs]
  [u]
    type = ArrayFunctionIC
    variable = u
    function = '1+x 2+y 1.5+x*y'
  []
  [v]
    type = FunctionIC
    variable = v
    function = '1+x+y'
  []
[]

[Kernels]
  [u_diffusion]
    type = ArrayDiffusion
    variable = u
    diffusion_coefficient = diffusivity
  []
  [u_p]
    type = ArrayMaterialPropertySource
    variable = u
    source = p
    source_derivative = 'dp/du'
    v = v
    source_coupled_derivatives = 'dp/dv'
  []
  [u_a]
    type = ArrayMaterialPropertySource
    variable = u
    source = a
    source_derivative = 'da/du'
    v = v
    source_coupled_derivatives = 'da/dv'
  []
  [v_diffusion]
    type = Diffusion
    variable = v
  []
  [v_c]
    type = MaterialPropertySourceArrayCoupling
    variable = v
    source = c
    source_derivative = 'dc/dv'
    u = u
    source_array_derivative = 'dc/du'
  []
[]

[BCs]
  [u_left]
    type = ArrayDirichletBC
    variable = u
    boundary = left
    values = '1 2 1.5'
  []
  [v_left]
    type = DirichletBC
    variable = v
    boundary = left
    value = 1
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
  dt = 0.1
  num_steps = 2
[]
