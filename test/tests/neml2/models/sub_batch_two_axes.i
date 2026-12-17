# The model of sub_batch_decay.i with its 4 sites arranged on two sub-batch axes, 2 x 2:
#   dx/dt = -k x + s,  k = 1,
# integrated by backward Euler, x_n = (x_{n-1} + dt s) / (1 + k dt). The source s is a plain
# (one value per quadrature point) input; y = sum_i x_i reduces over the sites to a plain output.
# [Settings] declares the site extents, which the eager runtime needs to split the history x~1 into
# (batch, 2, 2).

[Settings]
  [example_batch_shape]
    x = '(2; 2, 2)'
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
  [residual]
    type = ComposedModel
    models = 'rate integrate'
  []
  [update]
    type = ImplicitUpdate
    equation_system = 'eq_sys'
    solver = 'newton'
  []
  [row_sum]
    type = ScalarIntermediateSum
    from = 'x'
    to = 'x_rows'
  []
  [sum]
    type = ScalarIntermediateSum
    from = 'x_rows'
    to = 'y'
  []
  [model]
    type = ComposedModel
    models = 'update row_sum sum'
    additional_outputs = 'x'
  []
[]

[EquationSystems]
  [eq_sys]
    type = NonlinearSystem
    model = 'residual'
    unknowns = 'x'
    residuals = 'x_residual'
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
