# Physical SCZM verification

The example has three grains in a unit reference cube, an oblique cohesive plane and a triple junction. The mesh carries independent displacement nodes per grain. A tetrahedron contributes physical quadrature coordinates and weights. At each point the application evaluates the original eight tensor-product functions, including the mixed trilinear term, before applying the Cartesian extension stencils.

Run the focused MOOSE tests from the checkout root on a configured Mac.

```sh
./scripts/mac/moose.sh compile shifted_boundary_method
./scripts/mac/moose.sh test shifted_boundary_method physical_hex8 -j 3
./scripts/mac/moose.sh test shifted_boundary_method physical_hex8 -p 2 -j 2 --distributed-mesh
```

The same assembler also runs an unfitted TRI3 plane-strain case and a
TET4 finite-strain case on perturbed simplicial meshes. `prepare_simplex.py` generates
their master meshes and physical integration data. The HEX8 tests compare final master
displacements with the previous HEX8 implementation (commit `ecacb6b2b4c`) and compare
loaded residuals and Jacobian actions with the independent Python operator. See
`SCZMPhysicalAssembly.md` for the `SCZM_PHYSICAL_V1` geometry format.

For local experiments, activate the matching MOOSE environment and set `PYTHONPATH` to the NEML2 installation used by the executable when needed. The following creates a directory containing the input, geometry, and all data for the independent crystal check.

```sh
app="$PWD/modules/shifted_boundary_method/shifted_boundary_method-opt"
driver="$PWD/modules/shifted_boundary_method/test/tests/physical_hex8"
out="$PWD/.ai/sczm_physical/my_hex8_run"
python "$driver/prepare_hex8.py" "$out" --n 2 --order 2
cp "$driver"/{elastic.i,crystal.i,multislip.i} "$out/"
(
  cd "$out"
  "$app" -i crystal.i device=true \
    -snes_monitor_solution ascii:iterates.m:ascii_matlab \
    -snes_monitor_residual ascii:residual.m:ascii_matlab \
    -ksp_view_mat ascii:tangents.m:ascii_matlab
)
python "$driver/check_crystal.py" "$out"
```

`check_crystal.py` reconstructs accepted states from Exodus, independently calls the Python constitutive model at every physical bulk quadrature point, and applies the extension transpose after integrating the corner forces. It checks all free equations at each accepted increment and a centered directional derivative of the final loaded tangent. The cohesive check uses a singular-value decomposition for the midplane rotation. `check_objectivity.py OUT` generates an input that superposes a 37-degree rotation about an oblique axis. After solving that input, run `check_objectivity.py OUT --reference ORIGINAL` against the unrotated crystal output.

For elastic comparisons use `elastic.i` with the same three PETSc monitors and `check_operator.py OUT`. The switches `--small` and `--unprojected` match `finite=false` and `project=false`. Use `nearly_incompressible.i` with `Outputs/file_base=elastic_out`, then use `--nu .4995 --last-step` to compare the final load increment. Conservative quadrature measures alone do not verify trilinear virtual work. These comparisons keep the quadrature identical between the independent residuals. The neighboring `physical_sczm/check_hex8.py` compares independent physical integration rules.

For compiled NEML2 set `UserObjects/physical/crystal_eager=false` and `model_file=/absolute/path/to/metadata.json`. Compile both derivative pairs for this constitutive contract.

```sh
neml2-compile multislip.i --model model_with_pk2_stress --device cpu --dtype float64 \
    --dynamic-batch --no-stub --output-dir aoti \
    -d neml2_stress:deformation_gradient \
    -d plastic_deformation_gradient:deformation_gradient
```

Use the matching CUDA artifact, a CUDA-enabled build, `device=true` and `--compute-device=cuda` for hardware verification. The default crystal constitutive device follows the assembly execution space. The initial reference geometry file is read on every MPI rank, and the global PETSc insertion uses host staging. Reference basis data and matching-device constitutive inputs and outputs stay in the Kokkos execution space during quadrature.
