!include hevp.i

[UserObjects]
  inactive = flowstress
  [linear]
    type = ADHEVPLinearHardening
    yield_stress = 2
    slope = 10
    intvar_prop_name = ep_eqv
  []
  [flowrate]
    strength_prop_name := linear
  []
[]

[Materials/viscop]
  strength_user_objects := linear
[]
