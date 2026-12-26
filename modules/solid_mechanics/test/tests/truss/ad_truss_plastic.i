!include ad_truss_jacobian.i

[ICs]
  [stretch]
    type = FunctionIC
    variable = disp_x
    function = '0.08*x'
  []
[]

[Materials/linelast]
  type := ADPlasticTruss
  yield_stress = 0.5
  hardening_constant = 10
[]
