[Models]
  [scale]
    type = R2ScaleModel
    F = F
    G = G
  []
  [trace_model]
    type = R2TraceModel
    F = F
    t = t
  []
  [fail_window_model]
    type = R2TraceFailWindowModel
    F = F
    t = t
  []
  [weighted_model]
    type = R2WeightedSumModel
    F = F
    t = t
  []
[]
