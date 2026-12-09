!include elastic.i

physical_mesh := oblique_physical.msh
background_mesh := oblique_roots.msh
grains := '1 2'
contacts := Block1_Block2

[Kernels]
  inactive = 'ux3 uy3'
[]
[VectorPostprocessors]
  inactive = controls3
[]
