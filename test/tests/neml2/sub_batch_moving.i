# The model of sub_batch.i on a block that grows: the two elements on the right are active from the
# start, with x = (1 2 3 4) initially, and the two on the left join in the second step, where their
# old x is zero. With s = 1 each site follows x_n = (x_{n-1} + dt) / (1 + dt), and y = sum_i x_i.

[Mesh]
  [gmg]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 2
  []
  [right]
    type = SubdomainBoundingBoxGenerator
    input = gmg
    bottom_left = '0.5 0 0'
    top_right = '1 1 0'
    block_id = 1
  []
[]

[MeshModifiers]
  [grow]
    type = TimedSubdomainModifier
    times = '0.15'
    blocks_from = '0'
    blocks_to = '1'
    execute_on = 'TIMESTEP_BEGIN'
  []
[]

[NEML2]
  eager = true
  input = 'models/sub_batch_decay.i'
  [all]
    model = 'model'
    device = 'cpu'
    block = 1
    initialize_outputs = 'x'
    initialize_output_values = 'x0'
  []
[]

[Materials]
  [x0]
    type = GenericConstantArray
    prop_name = 'x0'
    prop_value = '1 2 3 4'
  []
[]

[Variables]
  [u]
  []
[]

[Kernels]
  [diffusion]
    type = Diffusion
    variable = u
  []
[]

[BCs]
  [left]
    type = DirichletBC
    variable = u
    boundary = left
    value = 1
  []
[]

[AuxVariables]
  [s]
    initial_condition = 1
  []
  [y]
    order = CONSTANT
    family = MONOMIAL
  []
[]

[AuxKernels]
  [y]
    type = MaterialRealAux
    variable = y
    property = y
    block = 1
  []
[]

[Postprocessors]
  [y_initial]
    type = PointValue
    variable = y
    point = '0.75 0.25 0'
  []
  [y_added]
    type = PointValue
    variable = y
    point = '0.25 0.25 0'
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  dt = 0.1
  num_steps = 3
[]

[Outputs]
  [out]
    type = CSV
    execute_on = TIMESTEP_END
  []
[]
