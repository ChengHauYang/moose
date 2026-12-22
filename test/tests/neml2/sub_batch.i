# A NEML2 model with a sub-batched (4-site) history x, carried as a stateful RealEigenVector
# material property and initialized from a MOOSE material. Each site follows
#   x_n = (x_{n-1} + dt s) / (1 + dt)
# with the plain source s = 1 + x (coordinate) gathered from an AuxVariable. The averages of sites
# 0 and 3 and of the plain output y = sum_i x_i are written to CSV; the domain is the unit square,
# so an integral is an average. With dt = 0.1 and avg(s) = 1.5 their exact values follow from the
# recursion above. The boundary condition on u makes Newton assemble a Jacobian, so a derivative
# requested from the command line (the sub_batch/derivative test: dy/ds = 4 dt / (1 + dt)) is
# computed.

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
  input = 'models/sub_batch_decay.i'
  [all]
    model = 'model'
    device = 'cpu'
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
  [reaction]
    type = MatReaction
    variable = u
    reaction_rate = y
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
  []
  [x_sites]
    order = CONSTANT
    family = MONOMIAL
    components = 4
  []
[]

[ICs]
  [s]
    type = FunctionIC
    variable = s
    function = '1 + x'
  []
[]

[AuxKernels]
  [x_sites]
    type = MaterialRealEigenVectorAux
    variable = x_sites
    property = x
  []
[]

[Postprocessors]
  [x_site0]
    type = ElementIntegralArrayVariablePostprocessor
    variable = x_sites
    component = 0
  []
  [x_site3]
    type = ElementIntegralArrayVariablePostprocessor
    variable = x_sites
    component = 3
  []
  [y]
    type = ElementAverageMaterialProperty
    mat_prop = y
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
  dt = 0.1
  num_steps = 3
[]

[Outputs]
  csv = true
[]
