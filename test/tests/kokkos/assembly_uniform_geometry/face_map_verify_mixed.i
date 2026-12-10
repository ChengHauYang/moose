# Verifies cached and general face physical maps on adjacent uniform and nonuniform blocks.

[Mesh]
  [gen]
    type = CartesianMeshGenerator
    dim = 3
    dx = '0.6 0.3 0.3'
    ix = '2 1 2'
    dy = '1.5'
    iy = '3'
    dz = '1.4'
    iz = '2'
    subdomain_id = '0 1 1'
  []
[]

[VectorPostprocessors]
  [face_map_errors]
    type = KokkosFaceMapVerifier
    execute_on = initial
  []
[]

[Problem]
  solve = false
[]

[Executioner]
  type = Steady
[]

[Outputs]
  csv = true
  execute_on = INITIAL
[]
