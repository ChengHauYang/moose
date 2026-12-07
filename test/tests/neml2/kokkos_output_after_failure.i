# Verify the NEML2 Kokkos output backend retrieves correct values after a failed NEML2 evaluation
# cuts the time step.
#
# R2TraceFailWindowModel emits t = trace(F) and raises the recoverable ConvergenceError while
# F_zz lies in (1.75, 2.25). Here
#   F_xx = 1e-3*(1+x+2*y),  F_yy = 5e-3*(1+x+2*y),  F_zz = t (time),  F_ij = 0 for i != j,
# so the step to t = 2 fails, the halved retry to t = 1.5 and the later steps succeed, and the trace
# varies across the NEML2 batch. The failed evaluation leaves no output, so the retriever fills its
# batch offsets with placeholders; it must rebuild them for the next successful output, or every
# quadrature point reads the wrong batch row and the average and maximum shift. The Kokkos kernel
# consumes t during the solve, so the retriever also runs during the failed evaluation.
#
# As in kokkos_scalar_output.i, the host backend is the oracle: the test spec runs this input with
# output_backend=moose and host kernel, boundary conditions, and postprocessors to generate the gold,
# then with output_backend=kokkos against the same gold.

[Mesh]
  [gmg]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 1
  []
[]

[Variables]
  [u]
  []
[]

[Kernels]
  [diff]
    type = KokkosMatDiffusionTest
    variable = u
    prop_name = t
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

[Functions]
  [fxx]
    type = ParsedFunction
    expression = '1e-3*(1+x+2*y)'
  []
  [fyy]
    type = ParsedFunction
    expression = '5e-3*(1+x+2*y)'
  []
  [fzz]
    type = ParsedFunction
    expression = 't'
  []
[]

[Materials]
  [F]
    type = GenericFunctionRankTwoTensor
    block = 0
    tensor_name = F
    tensor_functions = 'fxx 0 0 0 fyy 0 0 0 fzz'
  []
[]

[NEML2]
  input = models/kokkos_quantity_to_neml2.i
  load = models/kokkos_r2_scale.py
  eager = true
  device = cpu
  input_types = MATERIAL
  inputs = F
  [trace]
    model = fail_window_model
    block = 0
    output_backend = kokkos
  []
[]

[Postprocessors]
  [t_avg]
    type = KokkosElementAverageMaterialProperty
    mat_prop = t
    execute_on = timestep_end
  []
  [t_max]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = t
    value_type = max
    execute_on = timestep_end
  []
[]

[Executioner]
  type = Transient
  # ConstantDT halves dt on the failure and grows it back by a factor of 2, giving accepted times
  # 1, 1.5, 2.5, and 3.5.
  dt = 1
  end_time = 3.5
[]

[Outputs]
  csv = true
[]
