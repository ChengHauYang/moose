# CUDA handover

Local-only. Delete this file and the `[local-only]` commit that adds it, together with
`scripts/{cuda,mac}`, `scripts/harness` and `kokkos-cuda-stack`, once the CUDA work below is done.

## Branch layout

- `origin/frontier_working` (PR #28), which includes
  - `329744d4e0` `[neml2_kokkos]` Rebuild the Kokkos NEML2 output batch mapping after a failed
    evaluation (cutback retries after a recoverable NEML2 failure read the wrong batch rows).
  - `118b886a24` `[sbm]` Inherit the shifted cohesive zone F-bar setting from the bulk (explicit
    mismatch or mixed bulk rejected; object-level check in the four SCZM kernels' `initialSetup`).
  - the five `[sbm]` test commits on top (weighted traction patch, side weights and beta mean,
    interface sampler, rigid rotation, interface traction sampler without stabilization).
- the `[local-only]` harness commit (this file) on top of `frontier_working`.

`329744d4e0` and `118b886a24` were only syntax-checked on macOS before they were pushed: they have
not been compiled, linked or tested anywhere yet. That is the first job here.

## Steps

```bash
git fetch origin && git checkout <this branch>
./scripts/cuda/moose_cuda.sh doctor

# 1. F-bar guard (118b886a24)
./scripts/cuda/moose_cuda.sh compile shifted_boundary_method
./scripts/cuda/moose_cuda.sh test shifted_boundary_method fbar_configuration

# 2. NEML2 retriever fix (329744d4e0); the NEML2 tests live under test/tests/neml2 (scope framework)
./scripts/cuda/moose_cuda.sh compile framework
./scripts/cuda/moose_cuda.sh test framework kokkos_output_after_failure

# 3. The rest of the SCZM Kokkos tests, including the five test commits
./scripts/cuda/moose_cuda.sh test shifted_boundary_method 'kokkos_shifted_interface|sczm_weighted_traction_patch|sczm_rigid_rotation'
```

`test` adds `--compute-device=cuda` by default; a passing build alone does not prove GPU execution.
If a step fails, send the log (`./scripts/cuda/moose_cuda.sh logstat <log> --verbose` summarizes it)
back to the macOS side; fixes go onto `frontier_working` and this branch is rebased on it again.

## After this passes

Once the local macOS investigation (T21 gamma = 5, 20) is also complete, targeted Frontier
validation for Mark: Stage 3 with `stabilization_gamma = 5` first on the new head,
input unchanged (his three `KokkosTotalLagrangianStressDivergence` kernels set
`stabilize_strain = true`, which the cohesive zone now inherits).
