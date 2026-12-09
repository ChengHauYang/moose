!include elastic.i

[Variables]
  inactive = uz
[]
[UserObjects/physical]
  displacements := 'ux uy'
[]
[BCs]
  inactive = 'lz rz'
[]
