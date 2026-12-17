# The model of sub_batch_decay.i with a second, equal state z: at each of 4 sites,
#   dx/dt = -k x + s,  k = 1,
# integrated by backward Euler, x_n = (x_{n-1} + dt s) / (1 + k dt). The source s is a plain
# (one value per quadrature point) input; y = sum_i x_i reduces over the sites to a plain output.
# [Settings] declares the site extent, which the eager runtime needs to split the history x~1 into
# (batch, 4).

[Settings]
  [example_batch_shape]
    x = '(2; 4)'
    z = '(2; 4)'
  []
[]

[Models]
  [rate]
    type = ScalarLinearCombination
    from = 'x s'
    to = 'x_rate'
    weights = '-1 1'
  []
  [integrate]
    type = ScalarBackwardEulerTimeIntegration
    variable = 'x'
    time = 't'
  []
  [z_rate]
    type = ScalarLinearCombination
    from = 'z s'
    to = 'z_rate'
    weights = '-1 1'
  []
  [z_integrate]
    type = ScalarBackwardEulerTimeIntegration
    variable = 'z'
    time = 't'
  []
  [residual]
    type = ComposedModel
    models = 'rate integrate z_rate z_integrate'
  []
  [update]
    type = ImplicitUpdate
    equation_system = 'eq_sys'
    solver = 'newton'
  []
  [sum]
    type = ScalarIntermediateSum
    from = 'x'
    to = 'y'
  []
  [model]
    type = ComposedModel
    models = 'update sum'
    additional_outputs = 'x z'
  []
[]

[EquationSystems]
  [eq_sys]
    type = NonlinearSystem
    model = 'residual'
    unknowns = 'x z'
    residuals = 'x_residual z_residual'
  []
[]

[Solvers]
  [newton]
    type = Newton
    abs_tol = 1e-12
    rel_tol = 1e-10
    max_its = 10
    linear_solver = 'lu'
  []
  [lu]
    type = DenseLU
  []
[]
