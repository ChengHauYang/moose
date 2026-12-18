# A NEML2 model with a sub-batched state x (models/sub_batch_decay_sites.i) evaluated only on the
# interface between two blocks, with a different initial x, source s and per-site input r on each
# side. r is an array variable, constant in each block, so the neighbor side must read its own
# value. Old values are needed on both sides. Each site follows
#   x_n = (x_{n-1} + dt s r_i) / (1 + dt),
# y = sum_i x_i, and dy/ds = dt sum_i r_i / (1 + dt).
# A: x0 = 1 2 3 4, s = 1, r = 1 2 1 2;  B: x0 = 5 6 7 8, s = 3, r = 2 2 2 1.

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
  [interface]
    type = SideSetsBetweenSubdomainsGenerator
    input = B
    primary_block = 'A'
    paired_block = 'B'
    new_boundary = 'A_B'
  []
[]

[NEML2]
  eager = true
  input = 'models/sub_batch_decay_sites.i'
  [all]
    model = 'model'
    device = 'cpu'
    block = 'A B'
    interface = 'A_B'
    volume = false
    initialize_outputs = 'x'
    initialize_output_values = 'x0'
    inputs = 's r'
    input_types = 'MATERIAL VARIABLE'
    derivatives = 'y s'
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

[ICs]
  [r_A]
    type = ArrayConstantIC
    variable = r
    value = '1 2 1 2'
    block = 'A'
  []
  [r_B]
    type = ArrayConstantIC
    variable = r
    value = '2 2 2 1'
    block = 'B'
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
  [dyds_A_qp]
    type = InterfaceQpMaterialPropertyRealUO
    property = 'dy/ds'
    property_neighbor = 'dy/ds'
    boundary = 'A_B'
    interface_value_type = primary
    execute_on = TIMESTEP_END
  []
  [dyds_B_qp]
    type = InterfaceQpMaterialPropertyRealUO
    property = 'dy/ds'
    property_neighbor = 'dy/ds'
    boundary = 'A_B'
    interface_value_type = secondary
    execute_on = TIMESTEP_END
  []
[]

[AuxVariables]
  [r]
    order = CONSTANT
    family = MONOMIAL
    components = 4
  []
  [y_A]
    order = CONSTANT
    family = MONOMIAL
  []
  [y_B]
    order = CONSTANT
    family = MONOMIAL
  []
  [dyds_A]
    order = CONSTANT
    family = MONOMIAL
  []
  [dyds_B]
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
  [dyds_A]
    type = InterfaceValueUserObjectAux
    variable = dyds_A
    boundary = 'A_B'
    interface_uo_name = dyds_A_qp
    execute_on = TIMESTEP_END
  []
  [dyds_B]
    type = InterfaceValueUserObjectAux
    variable = dyds_B
    boundary = 'A_B'
    interface_uo_name = dyds_B_qp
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
  [dyds_A]
    type = SideAverageValue
    variable = dyds_A
    boundary = 'A_B'
  []
  [dyds_B]
    type = SideAverageValue
    variable = dyds_B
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
