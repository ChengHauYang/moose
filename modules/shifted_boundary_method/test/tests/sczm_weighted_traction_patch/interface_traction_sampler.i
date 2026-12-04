# Samples the PK1 traction of the shifted cohesive zone at every interface quadrature point with the
# test-only KokkosSCZMInterfaceTractionSampler, which also works without stabilization.

[VectorPostprocessors]
  [tsl]
    type = KokkosSCZMInterfaceTractionSampler
    boundary = 'Block1_Block2'
  []
[]
