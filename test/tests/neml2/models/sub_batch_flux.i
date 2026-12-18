# The model of sub_batch_blocks.i with one factor w for both sites: p_i = w D_i u_i.

[Settings]
  [example_batch_shape]
    u = '(2; 2)'
  []
[]

[Tensors]
  [D]
    type = Python
    expr = 'R2(torch.tensor([[[1, 0.3, 0], [0.2, 1, 0], [0, 0.1, 1]], [[2, 0.6, 0], [0.1, 0.5, 0], [0.2, 0, 0.5]]], dtype=torch.float64), sub_batch_ndim=1)'
  []
[]

[Models]
  [model]
    type = SiteVectorModel
    D = 'D'
  []
[]
