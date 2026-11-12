# A NEML2 model with a sub-batched (3-site) input u, a plain input v, and a sub-batched state w
# updated per site by backward Euler,
#   dw/dt = v u - w.
# Its outputs give a derivative of every block form:
#   p = v / u   site by site:         dp/du paired (one value per site), dp/dv plain (one per site)
#   a = w u     through the solve:    da/du full (sites x sites), da/dv plain (one per site)
#   c = sum_i w_i  over the sites:    dc/du full (one per site), dc/dv plain (one value)
# [Settings] declares the site extents, which the eager runtime needs.

[Settings]
  [example_batch_shape]
    u = '(2; 3)'
    w = '(2; 3)'
  []
[]

[Models]
  [vu]
    type = ScalarMultiplication
    from = 'v u'
    to = 'vu'
  []
  [rate]
    type = ScalarLinearCombination
    from = 'vu w'
    to = 'w_rate'
    weights = '1 -1'
  []
  [integrate]
    type = ScalarBackwardEulerTimeIntegration
    variable = 'w'
    time = 't'
  []
  [residual]
    type = ComposedModel
    models = 'vu rate integrate'
  []
  [update]
    type = ImplicitUpdate
    equation_system = 'eq_sys'
    solver = 'newton'
  []
  [p]
    type = ScalarMultiplication
    from = 'v u'
    to = 'p'
    reciprocal = 'false true'
  []
  [a]
    type = ScalarMultiplication
    from = 'w u'
    to = 'a'
  []
  [c]
    type = ScalarIntermediateSum
    from = 'w'
    to = 'c'
  []
  [model]
    type = ComposedModel
    models = 'update p a c'
    additional_outputs = 'w'
  []
[]

[EquationSystems]
  [eq_sys]
    type = NonlinearSystem
    model = 'residual'
    unknowns = 'w'
    residuals = 'w_residual'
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
