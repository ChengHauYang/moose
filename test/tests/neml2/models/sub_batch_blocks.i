# p = w D u and m = w u . (D u) at each of two sites (see sub_batch_blocks.py), with a different
# non-symmetric D at each site. With w given per site, every derivative is "paired": dp/du has one
# 3 x 3 block per site, dp/dw one 3 x 1 and dm/du one 1 x 3 block; dm/dw is one value per site.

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
  [model]
    type = SiteVectorModel
    D = 'D'
  []
[]
