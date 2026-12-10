# Verifies that the uniform face physical map cache produces values identical to the
# general shape-function path on every side and quadrature point. The mesh is an
# offset, anisotropic box of uniform HEX8 elements certified as uniform, so every
# face map call exercises the cached path; KokkosFaceMapVerifier compares it against
# the general path element-by-element and reports the global maximum absolute
# difference in inverse Jacobian, JxW, outward normal, and physical QP coordinates.
# Two-dimensional QUAD4 and mixed uniform/nonuniform variants are exercised via
# cli_args.

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 3
    nx = 4
    ny = 3
    nz = 2
    xmin = 0.3
    xmax = 1.5
    ymin = -0.2
    ymax = 1.3
    zmin = 1.0
    zmax = 2.4
  []
[]

[Variables]
  [u]
  []
[]

[Kernels]
  [diff]
    type = KokkosCoefDiffusion
    variable = u
    coef = 1
  []
[]

[BCs]
  [left]
    type = KokkosDirichletBC
    variable = u
    boundary = left
    value = 0
  []
  [right]
    type = KokkosDirichletBC
    variable = u
    boundary = right
    value = 1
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
