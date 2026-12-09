!include elastic.i

model_file = multislip.i
[UserObjects/physical]
  crystal_model = ${model_file}
  grain_orientations = '0 0 0 0.12 -0.07 0.04 -0.08 0.03 0.14'
  normal_stiffness := 1e5
  tangential_stiffness := 6e4
[]
[Functions]
  [pull]
    type = ParsedFunction
    expression = '0.09*t'
  []
  [shear_y]
    type = ParsedFunction
    expression = '0.03*t'
  []
  [shear_z]
    type = ParsedFunction
    expression = '-0.02*t'
  []
[]
[BCs/rx]
  function := pull
[]
[BCs/ry]
  function := shear_y
[]
[BCs/rz]
  function := shear_z
[]
[Executioner]
  type := Transient
  dt = .01
  num_steps = 2
[]
