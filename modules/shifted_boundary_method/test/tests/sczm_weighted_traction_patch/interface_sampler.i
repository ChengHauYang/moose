# Samples the interface state of action.i at every interface quadrature point with the test-only
# KokkosSCZMStabilizationSampler: the stabilized traction T, the weighted bulk traction T_h, the
# auxiliary jump j, beta, and the primary side weight.

[VectorPostprocessors]
  [qp]
    type = KokkosSCZMStabilizationSampler
    stabilization_data = sczm_stabilization_data
  []
[]
