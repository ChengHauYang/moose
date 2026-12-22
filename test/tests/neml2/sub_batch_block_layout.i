# ArraySiteFluxDivergence on 4 components needs 4 blocks of 3 x 3 in its flux derivative. Two blocks
# of 6 x 6 have the same number of values and the same full size, so only the block layout tells
# them apart; the kernel must stop with an error.

[Mesh]
  [gmg]
    type = GeneratedMeshGenerator
    dim = 3
    nx = 1
    ny = 1
    nz = 1
  []
[]

[Variables]
  [u]
    components = 4
  []
[]

[Materials]
  [flux]
    type = GenericConstantArray
    prop_name = 'flux'
    prop_value = '0 0 0 0 0 0 0 0 0 0 0 0'
  []
  [flux_derivative]
    type = GenericBlockDiagonalMatrix
    prop_name = 'flux_derivative'
    n_blocks = 2
    block_rows = 6
    block_cols = 6
    values = '1 0 0 0 0 0  0 1 0 0 0 0  0 0 1 0 0 0  0 0 0 1 0 0  0 0 0 0 1 0  0 0 0 0 0 1'
  []
[]

[Kernels]
  [flux]
    type = ArraySiteFluxDivergence
    variable = u
    flux = flux
    flux_derivative = flux_derivative
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
[]
