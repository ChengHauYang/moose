# A model whose output y = R s is sub-batched only through its 4-entry parameter grid R; it
# declares no [Settings] sub-batch extent, so the eager runtime cannot report y's extent before
# the first evaluation.

[Tensors]
  [R]
    type = Python
    expr = 'logspace(Scalar(-1.0).sub_batch, Scalar(0.0).sub_batch, 4)'
  []
[]

[Models]
  [model]
    type = ScalarLinearCombination
    from = 's'
    to = 'y'
    weights = 'R'
  []
[]
