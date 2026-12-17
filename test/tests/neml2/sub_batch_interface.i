# The model of sub_batch.i evaluated only on the interface between two blocks, with a different
# initial x and a different source s on each side. Old values are needed on both sides. Each site
# follows x_n = (x_{n-1} + dt s) / (1 + dt), and y = sum_i x_i.

[Mesh]
  [gmg]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 2
  []
  [A]
    type = SubdomainBoundingBoxGenerator
    input = gmg
    block_id = 0
    block_name = 'A'
    bottom_left = '0 0 0'
    top_right = '0.5 1 0'
  []
  [B]
    type = SubdomainBoundingBoxGenerator
    input = A
    block_id = 1
    block_name = 'B'
    bottom_left = '0.5 0 0'
    top_right = '1 1 0'
  []
  [break]
    type = BreakMeshByBlockGenerator
    input = B
    split_interface = true
  []
[]

[NEML2]
  eager = true
  input = 'models/sub_batch_decay.i'
  [all]
    model = 'model'
    device = 'cpu'
    block = 'A B'
    interface = 'A_B'
    volume = false
    initialize_outputs = 'x'
    initialize_output_values = 'x0'
    inputs = 's'
    input_types = 'MATERIAL'
  []
[]

[Materials]
  [x0_A]
    type = GenericConstantArray
    prop_name = 'x0'
    prop_value = '1 2 3 4'
    block = 'A'
  []
  [x0_B]
    type = GenericConstantArray
    prop_name = 'x0'
    prop_value = '5 6 7 8'
    block = 'B'
  []
  [s_A]
    type = GenericConstantMaterial
    prop_names = 's'
    prop_values = 1
    block = 'A'
  []
  [s_B]
    type = GenericConstantMaterial
    prop_names = 's'
    prop_values = 3
    block = 'B'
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
  [reaction]
    type = Reaction
    variable = u
  []
[]

[InterfaceKernels]
  # Reads y from both sides of the interface
  [source]
    type = MaterialPropertySource
    variable = u
    neighbor_var = u
    source = y
    dsource_du = 0
    dsource_du_neighbor = 0
    boundary = 'A_B'
  []
[]

[UserObjects]
  [y_A_qp]
    type = InterfaceQpMaterialPropertyRealUO
    property = y
    property_neighbor = y
    boundary = 'A_B'
    interface_value_type = primary
    execute_on = TIMESTEP_END
  []
  [y_B_qp]
    type = InterfaceQpMaterialPropertyRealUO
    property = y
    property_neighbor = y
    boundary = 'A_B'
    interface_value_type = secondary
    execute_on = TIMESTEP_END
  []
[]

[AuxVariables]
  [y_A]
    order = CONSTANT
    family = MONOMIAL
  []
  [y_B]
    order = CONSTANT
    family = MONOMIAL
  []
[]

[AuxKernels]
  [y_A]
    type = InterfaceValueUserObjectAux
    variable = y_A
    boundary = 'A_B'
    interface_uo_name = y_A_qp
    execute_on = TIMESTEP_END
  []
  [y_B]
    type = InterfaceValueUserObjectAux
    variable = y_B
    boundary = 'A_B'
    interface_uo_name = y_B_qp
    execute_on = TIMESTEP_END
  []
[]

[Postprocessors]
  [y_A]
    type = SideAverageValue
    variable = y_A
    boundary = 'A_B'
  []
  [y_B]
    type = SideAverageValue
    variable = y_B
    boundary = 'A_B'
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
