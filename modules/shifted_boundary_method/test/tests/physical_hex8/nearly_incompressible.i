!include elastic.i

[UserObjects/physical]
  poissons_ratio := 0.4995
[]
[Functions]
  [axial]
    type = ParsedFunction
    expression = '0.08*t'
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
  function := axial
[]
[BCs/ry]
  function := shear_y
[]
[BCs/rz]
  function := shear_z
[]
[Executioner]
  type := Transient
  dt = .02
  end_time = 1
[]
