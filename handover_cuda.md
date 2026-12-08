# CUDA handover

`frontier_working_cuda_and_mac` layers the CUDA and Mac development harness on
`frontier_working`. The previous PR #28 baseline, `8ae983e6eba`, passed the reported CUDA
regression. The following production commits require CUDA verification on the integrated head.

- `fe057b77e45` adds optional SCZM timestep updates, with first-step retry, later retry,
  restart and Jacobian regressions. Frozen stabilization remains the default. For the Voronoi
  research input, use `stabilization_gamma = 0.5` to reproduce the working case.
- `ae49310fa19` reports recoverable NEML2 residual failures to PETSc so a backtracking line
  search can shorten an invalid Newton trial. The PR #28 retriever fix is in its ancestry.

Fetch the rewritten harness branch without touching submodules. Start from a clean CUDA checkout
or a separate worktree if the previous checkout still has local changes or active simulations.
Use the CUDA stack configured by the harness, and record the integrated SHA and device used.

```bash
git fetch --no-recurse-submodules origin
git switch --detach origin/frontier_working_cuda_and_mac
./scripts/cuda/moose_cuda.sh doctor
./scripts/cuda/moose_cuda.sh compile framework
./scripts/cuda/moose_cuda.sh compile shifted_boundary_method
./scripts/cuda/moose_cuda.sh test shifted_boundary_method 'timestep_stabilization_update|fbar_configuration' --compute-device=cuda
./scripts/cuda/moose_cuda.sh test framework kokkos_output_after_failure --compute-device=cuda
```

Confirm the Kokkos CUDA adaptive cases ran, including first and later rejection, restart and the
Jacobian check. Host-only cases can be checked with the same TestHarness filter on CPU.

The backtracking regression input sets `NEML2/device = cpu`. Use the explicit device override
below to exercise the model on CUDA. Give each run a separate output base in a scratch directory.

```bash
input=test/tests/neml2/backtracking_domain_error.i
./scripts/cuda/moose_cuda.sh run framework "$input" NEML2/device=cuda Outputs/file_base=/tmp/sczm_backtracking_cuda_bt
./scripts/cuda/moose_cuda.sh run framework "$input" NEML2/device=cuda Executioner/line_search=none Outputs/csv=false
```

The backtracking case should report the constitutive failure, shorten the invalid trial, and
converge to `sqrt(2.8)`. The full-step control should report `DIVERGED_FUNCTION_DOMAIN`. Also
check a stateful CUDA CP case with a recoverable trial failure and a shorter valid trial. Compare
stress and material history against a clean run on the same accepted history. The failure-window
model exercises domain-error handling, while the stateful case exercises history restoration.

Record command lines, skips, solver status and logs. Bring any production fixes through
`frontier_working` and replay the harness commits above that branch. Further Frontier runs require
separate approval.
