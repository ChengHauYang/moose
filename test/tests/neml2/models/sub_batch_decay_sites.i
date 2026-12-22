# The model of sub_batch_decay.i with a source s r_i that also depends on a sub-batched input r: at
# each of 4 sites,
#   dx/dt = -x + s r,
# integrated by backward Euler, x_n = (x_{n-1} + dt s r) / (1 + dt), and y = sum_i x_i.
# [Settings] declares the site extents, which the eager runtime needs.

[Settings]
  [example_batch_shape]
    x = '(2; 4)'
    r = '(2; 4)'
  []
[]

[Models]
  [sr]
    type = ScalarMultiplication
    from = 's r'
    to = 'sr'
  []
  [rate]
    type = ScalarLinearCombination
    from = 'x sr'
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
    models = 'sr rate integrate'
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
