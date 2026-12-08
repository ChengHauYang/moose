# The residual is 2.8 - u^2 at each quadrature point. Newton from u=1 proposes
# u=1.9, where the existing trace model raises ConvergenceError. At half the
# step length u=1.45 is valid, on the same side of the failure window as the root.
[Mesh]
  [generated]
    type = GeneratedMeshGenerator
    dim = 1
    nx = 2
  []
[]

[Variables]
  [u]
    initial_condition = 1
  []
[]

[Kernels]
  [reaction]
    type = MatReaction
    variable = u
    reaction_rate = t
  []
  [forcing]
    type = BodyForce
    variable = u
    value = -2.8
  []
[]

[Materials]
  [zz]
    type = ParsedMaterial
    property_name = zz
    coupled_variables = u
    expression = u
  []
  [F]
    type = RankTwoTensorFromComponentProperties
    tensor_name = F
    tensor_values = '0 0 0 0 0 0 0 0 zz'
  []
  [rate_derivative]
    type = GenericConstantMaterial
    # trace(F) = F_zz = u for this input tensor.
    prop_names = 'dt/du'
    prop_values = 1
  []
[]

[NEML2]
  input = 'models/kokkos_quantity_to_neml2.i'
  load = 'models/kokkos_r2_scale.py'
  eager = true
  device = cpu
  input_types = MATERIAL
  inputs = F
  [trace]
    model = fail_window_model
  []
[]

[Postprocessors]
  [u_avg]
    type = ElementAverageValue
    variable = u
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  line_search = bt
  residual_and_jacobian_together = true
  petsc_options = '-snes_linesearch_monitor -snes_converged_reason'
  dt = 1
  dtmin = 1
  num_steps = 1
[]

[Outputs]
  csv = true
[]
