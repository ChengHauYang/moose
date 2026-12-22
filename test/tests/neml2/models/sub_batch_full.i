# The model of sub_batch_blocks.i followed by a second one that uses s = sum_i m_i as its factor:
#   q_i = s D_i u_i,   r_i = s u_i . (D_i u_i)
# Through s every site depends on all sites, so dq/du (6 x 6), dq/dw (6 x 2) and dr/du (2 x 6) are
# "full". None of them is symmetric and the last two are not square.

[Settings]
  [example_batch_shape]
    u = '(2; 2)'
    w = '(2; 2)'
  []
[]

[Tensors]
  [D]
    type = Python
    expr = 'R2(torch.tensor([[[1, 0.3, 0], [0.2, 1, 0], [0, 0.1, 1]], [[2, 0.6, 0], [0.1, 0.5, 0], [0.2, 0, 0.5]]], dtype=torch.float64), sub_batch_ndim=1)'
  []
[]

[Models]
  [first]
    type = SiteVectorModel
    D = 'D'
  []
  [s]
    type = ScalarIntermediateSum
    from = 'm'
    to = 's'
  []
  [second]
    type = SiteVectorModel
    w = 's'
    D = 'D'
    p = 'q'
    m = 'r'
  []
  [model]
    type = ComposedModel
    models = 'first s second'
  []
[]
