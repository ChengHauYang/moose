# Eager evaluation of a model whose output y has a sub-batch axis that the NEML2 input does not
# declare in [Settings]. MOOSE maps y as a Real property (nothing reports the axis before the first
# evaluation) and must stop with a message pointing at [Settings]/example_batch_shape.

[Mesh]
  [gmg]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 2
  []
[]

[NEML2]
  eager = true
  input = 'models/sub_batch_undeclared.i'
  [all]
    model = 'model'
    device = 'cpu'
  []
[]

[Variables]
  [u]
  []
[]

[Kernels]
  [diffusion]
    type = Diffusion
    variable = u
  []
  [reaction]
    type = MatReaction
    variable = u
    reaction_rate = y
  []
[]

[AuxVariables]
  [s]
    initial_condition = 1
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  dt = 0.1
  num_steps = 1
[]
