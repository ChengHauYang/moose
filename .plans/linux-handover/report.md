# Linux/CUDA report for handover_linux.md (0622126e69..4b5c86aa82), 2026-11-27

Box: mom-01, RTX A5000 (CC 8.6), CUDA 12.4, GCC 11, from-scratch stack via scripts/cuda/moose_cuda.sh.
Logs: this directory.

## Commits pushed to origin/frontier_working (on top of 3780835c55)

- 29f96e87ed `[sbm] Qualify makePrimaryInterfaceDatum in the SCZM Robin prepass`: CUDA build error.
- cb045e30fd `[framework] Match the current Kokkos NEML2 interface material rejection`: stale expect_err.
- ee36078cae `[sbm] Set test parameters on each test, not its group`: spec bug + section 5 pass 1.
- 97037ab551 `[sbm] Test NEML2 weighted traction trial laws on the CUDA device`: section 5 pass 2.

## Build

- test, solid_mechanics: pass, no warnings.
- shifted_boundary_method: FAILED under nvcc, fixed by 29f96e87ed.
  `KokkosSCZMStabilizationData.h(378): error: identifier "makePrimaryInterfaceDatum" is undefined` /
  `type name is not allowed`. The class is in the global namespace; an unqualified call with explicit
  template arguments needs C++20 ADL (P0846), and nvcc compiles the .K files as C++17.
- No new GCC/nvcc warnings in the section 1 files. Item (a): nvcc accepted the `= {}` default; no
  overload needed. Item (b): no duplicate-symbol or host/device mismatch at link.
- SBM unit tests `--gtest_filter='SCZM*'`: 18 passed.

## Section 3, Linux CPU

| Command | Result |
|---|---|
| SBM all | 303 passed, 40 skipped, 3 failed |
| SBM weighted_traction/grain/stiff, -p 2 --distributed-mesh | 69 passed, 50 skipped, 0 failed |
| solid_mechanics cohesive_zone_model/lagrangian/kokkos | 518 passed, 33 skipped, 4 failed |
| framework kokkos/neml2 | 290 passed, 22 skipped, 2 failed |

None of the failures comes from this range:
- `grain_boundary_case.grain_boundary_sczm_3d_separate_{grains,grains_list,interfaces}`:
  `Unable to open file ".../grain1_shell_3d.e"`. The eight `grain*_shell_3d.e` / `grain*_grain*_3d.e`
  meshes of 34f867e6c8 (before the range) were never committed; `.gitignore` `*.e` hides them.
  Mac action: `git add -f` them.
- `neml2/cohesive_zone_model.bilinear_mixed_{mode_I,power_law,shear}_moose`: EXODIFF, host
  BiLinearMixedModeTraction vs gold on near-zero values (worst: react_x -1.88e-10 vs -1.65e-10, rel
  0.12). Rebuilding with the 0622126e69 BiLinearMixedModeTraction.{h,C} fails identically, so the
  refactor in 94ff3bbe20 is not the cause. Tolerance/gold untouched, as asked.
- `kokkos/linear_elasticity.neml2_cpu_output_device_mismatch`, `kokkos/materials/parsed.parsed_material`:
  known pre-existing (.plans/neml2/host-interface-only-two-sided-handover.md).
- `neml2.kokkos_input_backend_restrictions/interface_material`: stale expect_err since b511509fe0
  (before the range); fixed by cb045e30fd, passes.

## Section 4, CUDA

| Command | Result |
|---|---|
| coupled_cubic_rejections / stress_recovery_rejections | 3 passed, 4 skipped |
| weighted_traction_stabilization/small_strain | 2 passed |
| weighted_traction_stabilization_cuda | 0 passed, 13 skipped (see below) |
| weighted_traction | 12 passed, 64 skipped, 0 failed |
| weighted_traction, CPU | 68 passed, 12 skipped, 0 failed |
| kokkos_ (SBM) | 75 passed, 113 skipped, 0 failed |
| solid_mechanics kokkos | 65 passed, 31 skipped, 0 failed |
| framework kokkos | 195 passed, 33 skipped, 2 failed |

- `weighted_traction_stabilization_cuda` skipped everything with "cuda not in compute devices": the
  TestHarness passes no group parameter except requirement/design/issues to tests (Parser.py, same on
  upstream next). Group-level `compute_devices`, `capabilities`, `recover`, `max_parallel` and
  tolerances in kokkos_shifted_interface/tests and grain_boundary_case/tests were all ignored; that is
  why these tests ran on CPU on the Mac ("Torch not compiled with CUDA"). Fixed by ee36078cae. After
  it, all 13 pass on CUDA (9 serial, 13 with -p 2 --distributed-mesh), including
  total_lagrangian_fbar_recovery_solution against the Mac gold.
- framework `kokkos/problems/eigen_problem.{newton,pjfnk}_gpu`: `BVMAT does not support the requested
  vector type: seqkokkos` (SLEPc in this stack). Upstream tests, untouched by the range.
- Items (d)-(f): recovery and bilinear softening tests pass on CUDA; "Generalized SCZM Robin solve
  failed" appears in no log.
- Item (c), `-Xptxas -v` on KokkosSCZMInterfaceKernelTotalLagrangian: ResidualLoop 154 registers,
  288 B stack, no spill; JacobianLoop 255 registers, 3344 B stack, 8 B spill; OffDiagJacobianLoop 255
  registers, 2752 B stack, 20 B spill.
- Item (g) / timing: on these small meshes the NEML2 children with NEML2/device=cuda take 0-30% more
  wall time than on CPU (e.g. salehani_jacobian 4.5 s CPU vs 5.2 s CUDA, 2d_neml2_jacobian 8.7 vs
  9.0 s). Native-law tests are equal on both devices. The per-batch host gather is not a dominant cost here.

## Section 5

Pass 1 (ee36078cae): every Kokkos child of salehani_irani, bilinear_mixed_mode, neml2_traction,
bilinear_mixed_mode_neml2, neml2_traction_laws, neml2_weighted_traction_rejections and
grain_boundary_case.kokkos_weighted_traction now runs on `cpu cuda xpu`; host children stay on CPU.
All pass on CUDA, and every rejection's expect_err still matches.

Pass 2 (97037ab551): new CUDA-only groups with NEML2/device=cuda:
neml2_traction_weighted_traction_cuda (5), bilinear_mixed_mode_neml2_weighted_traction_cuda (3),
neml2_traction_laws_weighted_traction_cuda (4), grain_boundary_case.kokkos_weighted_traction_cuda (2).
All 14 pass. Nothing left on CPU for a device failure.

Tolerances moved from groups to tests in ee36078cae: `difference_tol = 1e-7` onto the two small-strain
Jacobian tests (was inf), `abs_zero`/`rel_err = 1e-8` onto weighted_traction_stabilization_solution;
`ratio_tol = 1e-7` dropped, as it equals the default. All pass on CPU and CUDA.

## Final sweep at 97037ab551

- SBM CUDA: 126 passed, 234 skipped, 0 failed. SBM -p 2 --distributed-mesh CUDA (weighted_traction|
  grain|stiff): 47 passed, 0 failed.
- SBM CPU: 294 passed, 63 skipped, 3 failed (the missing 3D meshes).
- SBM CPU --recover (kokkos_shifted_interface|grain_boundary_case): 27 passed, 1 failed:
  `sczm_tl_fbar_off_host` "The ComputeLagrangianStrain "bulk_strain" was stored in restart but no
  longer exists". Test added in ae13fc1e71 (before the range), not touched here.

Same latent group-parameter bug upstream: test/tests/mfem/nonlinear,
test/tests/meshgenerators/coarsen_block_generator, modules/contact mortar_tm/2drz/frictionless_second.

# Final validation, 2026-11-29 (after Mac commit e2b1be7ecf)

## History

- Branch `frontier_working`, HEAD = origin/frontier_working = `e2b1be7ecf`, reached by a fast-forward
  pull. No divergence; nothing to push.
- All five fixes are ancestors of HEAD. The apparent discrepancy came from the order of the 2026-11-27
  list, not from the history, which is linear:
  `3780835c55` (handover, kept) -> `29f96e87ed` -> `cb045e30fd` -> `ee36078cae` -> `97037ab551` -> `e2b1be7ecf`.
- The eight `grain_boundary_case/*_3d.e` meshes are tracked (`git ls-files`).
- Working tree: no tracked modifications. Only untracked local material remains (scripts/cuda,
  scripts/harness, kokkos-cuda-stack, profiling results, .plans), all preserved.

## Build freshness

Since 97037ab551 only specs and meshes changed. An incremental build at HEAD recompiled only the three
framework unity files that include the regenerated git-revision header, then relinked; no SBM or
solid_mechanics source recompiled. `moose_cuda.sh status`: all binaries OK.

## Previously failing mesh tests (grain_boundary_sczm_3d_separate_{grains,grains_list,interfaces})

- CPU: all 3 OK. grain_boundary_case: 30 passed, 2 skipped (the CUDA-only copies), 0 failed.
- CUDA: correctly skipped ("cuda not in compute devices"). These are host SCZM inputs with no Kokkos
  objects and the default CPU-only gating. grain_boundary_case on CUDA: 4 passed, 28 skipped, 0 failed.

## Final regression at e2b1be7ecf

| Run | Passed | Skipped | Failed |
|---|---|---|---|
| SBM, CUDA | 126 | 234 | 0 |
| SBM, CPU | 297 | 63 | 0 |
| SBM weighted_traction/grain/stiff, -p 2 --distributed-mesh, CUDA | 60 | 73 | 0 |
| same, CPU | 56 | 77 | 0 |
| framework neml2, CPU | 93 | 4 | 0 |
| framework neml2, CUDA | 3 | 94 | 0 |
| SBM unit `SCZM*` | 18 | - | 0 |

- All skips are device gating or parallel/mesh-mode gating; none comes from a missing capability.
- The NEML2 CUDA-only groups (14 tests) and all 13 weighted_traction_stabilization_cuda tests pass.
- `neml2.kokkos_input_backend_restrictions/interface_material` passes (fix cb045e30fd present).
- solid_mechanics and full framework kokkos results are reused from 2026-11-27: no source under
  framework/, test/, or modules/solid_mechanics changed since then.

## Backends

Checked with nsys on `sczm_bilinear_neml2.i` + `salehani_traction_neml2.i`:
- `--compute-device=cuda NEML2/device=cuda`: 20 MOOSE Kokkos functor kernels on the GPU (residual,
  Jacobian, interface material, SCZM Robin prepass) and 16 torch kernels: Kokkos and NEML2 on the GPU.
- `--compute-device=cpu`: 0 torch kernels (NEML2 on the CPU), but the same 20 MOOSE Kokkos kernels
  still run on the GPU. `--compute-device` selects the libtorch and MFEM device only (MooseApp.C
  parameter doc); Kokkos always uses its default execution space, CUDA in this build. So the Linux "CPU"
  sweeps cover the GCC-compiled host objects and NEML2 on the CPU, while the Kokkos host (Serial)
  backend of this range is covered only by the Mac CPU build. This is upstream behavior, not a range
  regression.

## Remaining failures, all pre-existing and outside the range (not fixed, per scope)

- solid_mechanics `neml2/cohesive_zone_model.bilinear_mixed_{mode_I,power_law,shear}_moose`: the
  0622126e69 sources fail identically (A/B rebuild above).
- solid_mechanics `kokkos/linear_elasticity.neml2_cpu_output_device_mismatch`, framework
  `kokkos/materials/parsed.parsed_material`: documented in
  .plans/neml2/host-interface-only-two-sided-handover.md.
- framework `kokkos/problems/eigen_problem.{newton,pjfnk}_gpu`: SLEPc `BVMAT does not support the
  requested vector type: seqkokkos`; upstream tests.
- SBM `sczm_tl_fbar_off_host` under `--recover`: test from ae13fc1e71, before the range.

## Reproducing the CUDA build

### Software

| Component | Version / source |
|---|---|
| Host | mom-01, Ubuntu 22.04, kernel 5.15, 32 cores |
| GPU | 2x NVIDIA RTX A5000, compute capability 8.6, driver 550.54.15 |
| CUDA | 12.4 (nvcc V12.4.131), /usr/local/cuda |
| Compilers | /usr/bin/gcc-11, g++-11 11.4.0; /usr/bin/gfortran-9 9.5.0 |
| MPI | Open MPI 4.1.6, CUDA-aware, built into kokkos-cuda-stack/prefix |
| PETSc | 3.25.4, in prefix, with CUDA (arch 86), Kokkos 4.7.04 + Kokkos-Kernels, HYPRE, SLEPc, MUMPS, SuperLU_dist, STRUMPACK, 64-bit indices; system BLAS/LAPACK (kokkos-cuda-stack/scripts/build_petsc.sh) |
| libMesh | 1.9.0-pre, submodule 69c4f84efc, in prefix |
| WASP | submodule 5.0.0-12-g4eb02a2, in prefix |
| Python / torch | miniforge base Python 3.12.9 venv kokkos-cuda-stack/neml2-venv; torch 2.13.0a0+gitcf30153, CUDA 12.4, built from submodule framework/contrib/pytorch (v2.13.0) |
| NEML2 | 3.1.0, submodule framework/contrib/neml2 v3.1.0-6-g12f3d599, pip-installed into the venv |
| Nsight Systems | 2024.2.3.38, kokkos-cuda-stack/nsight-systems/2024.2.3 (gitignored) |
| MOOSE configure | ENABLE_KOKKOS=true, ENABLE_KOKKOS_GPU=true, ENABLE_LIBTORCH=true, ENABLE_NEML2=true, LIBTORCH_DIR/NEML2_DIR in the venv, MFEM off (conf_vars.mk) |

The exact dependency identities (source hashes, recipes, toolchain, artifacts) are recorded in
`kokkos-cuda-stack/.cuda-cli/dependency-*.json`; `moose_cuda.sh status` compares against them.

### Environment

`scripts/cuda/moose_cuda.sh` sets up the environment itself (`moose_cuda_common.sh`:
`cuda_build_env` / `cuda_runtime_env`). It purges Conda build variables through
`kokkos-cuda-stack/scripts/env.sh`, exports `PETSC_DIR=LIBMESH_DIR=WASP_DIR=kokkos-cuda-stack/prefix`,
`PETSC_ARCH=""`, `CUDA_ARCH=86`, `TORCH_CUDA_ARCH_LIST=8.6`, `OMPI_CC/CXX/FC=gcc-11/g++-11/gfortran-9`,
`OpenBLAS_HOME=$HOME/miniforge/envs/moose`, and puts prefix/bin, the venv, miniforge/bin and CUDA on
PATH. Do not activate a Conda env first.

### Commands

```bash
git switch frontier_working && git pull --ff-only          # e2b1be7ecf
# restore the untracked harness if missing (see inventory below)
git archive origin/neml2-v3-kokkos-solid-mechanics-LD-mac \
    scripts/cuda scripts/harness kokkos-cuda-stack/scripts | tar -x
T=./scripts/cuda/moose_cuda.sh
$T doctor && $T status                       # all OK expected
# only on a fresh box: $T init -j 32         (OpenMPI -> PETSc -> libMesh -> WASP -> NEML2, ~1.5 h
#                                             plus 60-90 min for torch)
$T compile test -j 32
$T compile solid_mechanics -j 32
$T compile shifted_boundary_method -j 32
bash -c 'source scripts/cuda/moose_cuda_common.sh && cuda_build_env &&
         make -C modules/shifted_boundary_method/unit -j 32'
bash -c 'source scripts/cuda/moose_cuda_common.sh && cuda_runtime_env &&
         cd modules/shifted_boundary_method/unit &&
         ./shifted_boundary_method-unit-opt --gtest_filter="SCZM*"'
$T test shifted_boundary_method -j 4                                   # CUDA (the default)
$T test shifted_boundary_method -j 16 --compute-device=cpu
$T test shifted_boundary_method 'weighted_traction|grain_boundary_case|sczm_stiff_interface' \
    -j 4 -p 2 --distributed-mesh                                       # add --compute-device=cpu for CPU
$T test framework neml2 -j 8 --compute-device=cpu
```

`$T test` runs `run_tests` in the target directory with `--compute-device=cuda` unless overridden and
writes a log to kokkos-cuda-stack/logs/. Running `./run_tests` directly works too, but only after
the same environment has been exported.

## Untracked files needed to reproduce

All 31 harness files are identical to the copies tracked on `origin/neml2-v3-kokkos-solid-mechanics-LD-mac`
(commit 433aa30b14, "[local-only] Add mac and cuda build harnesses, ..."), checked file by file.
`frontier_working` does not track them.

| Path | Role | Needed? |
|---|---|---|
| scripts/cuda/moose_cuda.sh, moose_cuda_common.sh, moose_cuda_state.py | build/test CLI, environment, dependency identity checks | essential |
| kokkos-cuda-stack/scripts/env.sh | Conda purge and toolchain environment, sourced by the CLI | essential |
| kokkos-cuda-stack/scripts/build_{openmpi,petsc,libmesh,wasp,neml2,moose}.sh, all.sh | dependency recipes used by `init` | essential for a fresh box |
| kokkos-cuda-stack/scripts/nsys_select.sh | profiler selection, sourced by the CLI at startup | essential (the CLI fails without it) |
| kokkos-cuda-stack/scripts/activate.sh | interactive shell environment (direnv) | convenience |
| kokkos-cuda-stack/scripts/run_benchmark.sh, nsys-shim/nsys | profiling | optional |
| scripts/cuda/README.md, scripts/cuda/tests, scripts/harness/* | docs, self-tests, log compare/logstat utilities | optional for this build |
| kokkos-cuda-stack/prefix, neml2-venv, nsight-systems, .cuda-cli | installed stack and its identity records (gitignored or untracked, large) | machine-local; rebuild with `init` |

Recommendation: keep the scripts on the tracked local-only branch `neml2-v3-kokkos-solid-mechanics-LD-mac`
(already pushed to origin), never in upstream PRs, and restore them with the `git archive` command
above after switching to `frontier_working`. Two alternatives avoid repeated restores: add the
paths to `.git/info/exclude` so they stay as ignored local files, or move them to a separate small
repository. Back up `kokkos-cuda-stack/.cuda-cli` with the stack, since it records what was built.

## Evidence locations

- This handover: `.plans/linux-handover/`
  - `report.md` (this file)
  - build logs `build-*.log`, `rebuild_after_ab.log`, `ab_bilinear_build.log`, `final2_build_*.log`
  - test logs: `s3_*` (section 3), `s4_*` (section 4), `s5_*`, `p2_*` (section 5),
    `final_*` (2026-11-27), `final2_*` (2026-11-29)
  - `evidence/nsys/`: CUDA vs CPU backend profiles (`*.nsys-rep`, kernel summaries `*.kern.csv`,
    run logs)
  - `evidence/ptxas/`: `-Xptxas -v` output for KokkosSCZMInterfaceKernelTotalLagrangian and the
    compile command
- Raw harness logs with the full TestHarness output: `kokkos-cuda-stack/logs/cli-*-202611{27,29}-*.log`
- Earlier GPU qualification profiles (not this handover): `cuda-qualification/`,
  `modules/shifted_boundary_method/test/tests/kokkos/plasticity_LD_sczm/results/` (1.8 GB, untracked;
  holds .qdstrm files over GitHub's 100 MB limit, so never `git add` that directory)

## Reproducibility risks

1. The stack is not independent of Conda at run time. libtorch was built against OpenBLAS from
   `~/miniforge/envs/moose` (`OpenBLAS_HOME`), and `shifted_boundary_method-opt` loads
   `libopenblas.so.0`, conda's MPICH `libmpi.so.12`, libfabric/UCX from that env, and libstdc++/libgomp
   from miniforge base, next to the stack's Open MPI `libmpi.so.40` (`ldd`; the linker also warns
   "libmpi.so.12 ... may conflict with libmpi.so.40"). Everything passed, but updating or removing
   the `moose` env breaks or changes these binaries, and two MPI libraries in one process are a latent
   symbol-clash risk. Pinning that env or building torch against system or stack BLAS would remove it.
2. The harness scripts are untracked on `frontier_working` and vanish on checkout from a branch that
   tracks them (see inventory).
3. torch is a 60-90 minute source build from the pytorch submodule; no wheel provides the APIs NEML2
   needs for CUDA 12.4.
4. Kokkos host-backend coverage on Linux needs a CPU-only Kokkos build (see Backends).
5. The stack hard-codes CUDA arch 86 (RTX A5000); another GPU needs `CUDA_ARCH` and
   `TORCH_CUDA_ARCH_LIST` set and a full rebuild.
6. Nsight Systems 2024.2.3 is a machine-local, gitignored install; the CUDA 12.4 nsys 2023.4.4
   intermittently fails report import.

## Status

The handover is complete: the range builds with GCC and nvcc, passes on CPU and CUDA including
distributed-mesh runs, and has no range-induced regression. The handover commit 3780835c55 is still
in history; dropping it means rewriting shared history, which was left to the Mac side.
