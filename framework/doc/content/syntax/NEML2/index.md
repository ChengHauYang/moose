# NEML2 syntax

!if! function=hasCapability('neml2')

The `[NEML2]` block in the MOOSE input file is the entry point for defining NEML2 material model(s). All parameters are listed at [the bottom of the page](syntax/NEML2/index.md#syntax-list).

!alert note
This page is +user-facing+, i.e., the [Input file syntax](syntax/NEML2/index.md#input-syntax) section explains how to write the MOOSE input file in order to connect MOOSE to NEML2 for material modeling. +For developers+, please refer to the [NEML2Action](NEML2Action.md) and [NEML2ActionCommon](NEML2ActionCommon.md) pages regarding what objects are constructed by the underlying Action.

## Evaluation domains id=domains

A NEML2 model is evaluated at quadrature points. Each sub-block chooses which quadrature points to
use with three independent parameters:

| Parameter                  | Quadrature points that are evaluated                                                                                                                                    | Default |
| :------------------------- | :---------------------------------------------------------------------------------------------------------------------------------------------------------------------- | :------ |
| [!param](/NEML2/volume)    | Element interiors                                                                                                                                                       | `true`  |
| [!param](/NEML2/boundary)  | Sides in the listed sidesets that bound the NEML2 domain: the other side has no element, or its element lies outside [!param](/NEML2/block). Only the side inside the domain is evaluated. | empty   |
| [!param](/NEML2/interface) | +Both+ sides of the listed sidesets whose two sides both lie inside the NEML2 domain.                                                                                   | empty   |

At least one domain must be selected, which gives seven supported cases (V = volume, B = boundary,
I = interface):

| Case      | Settings                                                    |
| :-------- | :---------------------------------------------------------- |
| V         | `volume = true` (default)                                   |
| B         | `volume = false`, `boundary = '...'`                        |
| I         | `volume = false`, `interface = '...'`                       |
| V + B     | `volume = true`, `boundary = '...'`                         |
| V + I     | `volume = true`, `interface = '...'`                        |
| B + I     | `volume = false`, `boundary = '...'`, `interface = '...'`   |
| V + B + I | `volume = true`, `boundary = '...'`, `interface = '...'`    |

### Example

The sub-block below evaluates the model `sum = A + B` in all three domains, with `A = x` taken from a
variable and `B = y + t` taken from a material property:

!listing test/tests/neml2/evaluation_domains.i block=NEML2

After the first time step ($t = 1$), the average of `sum` is 2.0 over the volume, 1.5 on the `left`
boundary ($x = 0$), and 2.0 on the interface at $x = 0.5$. Each value is computed from inputs at that
domain's own quadrature points. Side values are not copied from the volume.

### Choosing the domains

Select a domain for every place where a NEML2 output is used:

| Object that uses the NEML2 output                                                  | Required setting             |
| :--------------------------------------------------------------------------------- | :--------------------------- |
| Kernels, block materials, element postprocessors                                   | `volume = true`              |
| Boundary conditions or side postprocessors on sideset `S` on the edge of the NEML2 domain | `S` is listed in `boundary`  |
| Interface kernels or interface postprocessors on internal sideset `S`              | `S` is listed in `interface` |

An output exists only where it was evaluated. Using it anywhere else is an error. For example, a
side postprocessor on `left` fails if `volume = true` but `left` is not listed in `boundary`. MOOSE
does not reuse volume values on a side, because volume and side quadrature points are at different
locations.

On an interface, an output is published to each evaluated side (see the table below): an interface
kernel reads the primary side with `getMaterialProperty` and the neighbor side with
`getNeighborMaterialProperty`. With `volume = false`, [!param](/NEML2/interface_output_side) can
restrict this to one side.

The NEML2 domain is the set of blocks in [!param](/NEML2/block), or all mesh blocks when
[!param](/NEML2/block) is empty. MOOSE evaluates a boundary on the element that owns each side (see
[DomainUserObject side execution](syntax/UserObjects/index.md#domain-user-object-side-execution)).
Each side of a selected sideset is one of four cases, which each parameter accepts as follows:

| Side of the sideset                                                      | `boundary`              | `interface`           |
| :----------------------------------------------------------------------- | :---------------------- | :-------------------- |
| 1. Owner in the NEML2 domain, no other element (external boundary)       | Owner side evaluated    | Rejected              |
| 2. Owner in the NEML2 domain, other element outside it                   | Owner side evaluated    | Owner side evaluated  |
| 3. Owner and other element both in the NEML2 domain                      | Owner side evaluated    | Both sides evaluated  |
| 4. Owner outside the NEML2 domain, other element inside it (reversed)    | Rejected                | Other side evaluated  |

An `interface` sideset is evaluated, and its outputs published, only on the sides whose element lies
in the NEML2 domain. Every side of an `interface` sideset must be the same one of cases 2, 3, and 4,
so that each output is published to a definite side. The same sideset cannot be listed in both
`boundary` and `interface`.

Case 3 in `boundary` is a special use. Only the owning element's side is evaluated, so NEML2 outputs
do not exist on the other side and cannot be used there, for example as the neighbor value of an
interface kernel. List the sideset in `interface` to evaluate both sides.

### Boundary of a block-restricted domain id=block-restricted-boundary

When a `[NEML2]` sub-block is restricted to a subset of subdomains via [!param](/NEML2/block), an
internal sideset along the edge between the NEML2 block and a neighboring block outside
[!param](/NEML2/block) bounds the NEML2 domain (case 2). Only the side inside the NEML2 domain has
the NEML2 model and is evaluated. List such a sideset in [!param](/NEML2/boundary) when the outputs
are consumed by boundary objects, or in [!param](/NEML2/interface) when they are consumed by
interface objects (see [#heterogeneous-interface]).

Every side of a `boundary` sideset must be owned by an element inside [!param](/NEML2/block). If a
sideset is oriented the other way (case 4), `NEML2Action` rejects it during setup rather than
skipping it silently. Rebuild the sideset with [SideSetsBetweenSubdomainsGenerator.md] with
`primary_block` set to the NEML2 block and `paired_block` set to the adjacent block:

```
[Mesh]
  ...
  [interface]
    type = SideSetsBetweenSubdomainsGenerator
    input = ...
    new_boundary = left_block_right_block
    primary_block = left_block
    paired_block = right_block
  []
[]
```

The input below restricts the NEML2 model to `left_block` and evaluates it in the volume of
`left_block`, on the external boundary `left`, and on the `left_block` side of
`left_block_right_block`:

!listing test/tests/neml2/block_restricted_boundary.i block=Mesh NEML2

### Different models across an interface id=heterogeneous-interface

Two sub-blocks with disjoint [!param](/NEML2/block) can provide the two sides of an interface
between their blocks, for example an elastic model in `A` and a plastic model in `B`. List the same
sideset in [!param](/NEML2/interface) of both sub-blocks with `volume = false`. Each sub-block
evaluates the interface only on the sides in its own block, so its model sees only its own inputs,
and publishes its outputs only to those sides; the two sub-blocks therefore write disjoint sides
and [!param](/NEML2/interface_output_side) is not needed. A stateful model keeps its state only on
its own sides.

```
[NEML2]
  [A]
    block = A
    volume = false
    interface = A_B
    ...
  []
  [B]
    block = B
    volume = false
    interface = A_B
    ...
  []
[]
```

Either orientation of `A_B` works, but every side of it must have `A` on the same side, as the
directional block-pair sidesets from [BreakMeshByBlockGenerator.md] and the sidesets from
[SideSetsBetweenSubdomainsGenerator.md] do.

### Selecting every sideset id=any-boundary-id

Two keywords select sidesets by their cases relative to the sub-block's NEML2 domain:

- `boundary = ANY_DOMAIN_BOUNDARY_ID` selects every sideset on the boundary of the NEML2 domain,
  i.e. every sideset whose sides touching the domain are all case 1 or 2. The domain boundary is
  relative to the NEML2 domain, not the mesh: with `block = A`, it selects the external sidesets of
  `A` and a sideset between `A` and another block `B` owned by `A`.
- `interface = ANY_BOUNDARY_ID` selects every sideset whose sides are all case 3. A sideset between
  `A` and a block outside the NEML2 domain is not an interface of the domain and is not selected.

`boundary = ANY_BOUNDARY_ID` and `interface = ANY_DOMAIN_BOUNDARY_ID` are errors. The keywords may be
combined with sideset names; a named sideset keeps the parameter it is listed under. Sidesets that do
not touch the NEML2 domain are ignored, and the two keywords never select the same sideset.
Selection is per sideset: a side between `A` and `B` that belongs to no sideset is never selected,
so create one with [SideSetsBetweenSubdomainsGenerator.md] as shown above.

`NEML2Action` reports an error when a keyword matches no sideset, or when a sideset touching the NEML2
domain cannot be classified for the keyword:

- for `ANY_DOMAIN_BOUNDARY_ID`, a sideset with a case 4 side, or with case 1 or 2 sides mixed with
  case 3 sides (list it in `boundary` by name to evaluate every side on its owner);
- for `ANY_BOUNDARY_ID`, a sideset with case 3 sides mixed with case 1, 2, or 4 sides.

!listing test/tests/neml2/any_boundary_id.i block=NEML2

### Where the inputs come from

In every domain, NEML2 inputs are read at that domain's quadrature points:

- +Variables and functions+ are evaluated at each quadrature point. On a side, a variable gives its
  value on that side; it does not need to be a boundary or interface variable.
- +Material properties from ordinary block materials+ are read from the volume material data in
  element interiors, from the face material data on selected boundaries and on the current side of an
  interface, and from the neighbor material data on the other side of an interface. Each material
  input must therefore be available in every selected domain.
- +Material properties from an `InterfaceMaterial`+ are stored separately by MOOSE and must be listed
  in [!param](/NEML2/interface_material_inputs). Such properties exist only on internal interfaces,
  so this option requires `volume = false` and an empty `boundary`.

## Input File Syntax id=input-syntax

The basic structure of the `[NEML2]` block is shown below.

!listing test/tests/neml2/custom_model.i block=NEML2

The `[NEML2]` block has two parts:

1. A common area directly underneath the `[NEML2]` block.
2. Nested sub-blocks.

In the above example, there is only one sub-block named `[all]`. However, there can be as many sub-blocks as appropriate. Most of the parameters specified in the common area are also applied to each sub-block. In the case where a parameter is defined both in the common area and under a sub-block, the parameter defined under the sub-block takes precedence.

Sub-blocks are used to specify multiple NEML2 material models used in the same simulation. The following example demonstrates the use of sub-blocks to specify two NEML2 material models on two different subdomains.

!listing test/tests/neml2/blocks_different_model.i block=NEML2

In each sub-block, there are a total of 6 groups of parameters that can be specified:

1. Configuration of the model
2. Transfer of input variables
3. Transfer of model parameters
4. Transfer of output variables
5. Transfer of derivatives (of output variables w.r.t. input variables)
6. Transfer of derivatives (of output variables w.r.t. model parameters)

The configuration of model is controlled by parameters such as [!param](/NEML2/model), [!param](/NEML2/device), etc., each of which is explained in the syntax documentation at the bottom of the page.

NEML2 models run through one of two runtimes, selected by [!param](/NEML2/eager). By default (`eager = false`) the *cpp-aoti* runtime evaluates an ahead-of-time-compiled artifact produced by `neml2-compile`, with no Python interpreter at runtime; here [!param](/NEML2/input) is the artifact folder that `neml2-compile` writes (the `metadata.json` inside it, or the legacy `<model>_aoti.i` stub, are also accepted). Setting `eager = true` selects the *cpp-eager* runtime, which embeds a Python interpreter and loads the model directly from the source NEML2 input file given by [!param](/NEML2/input). The cpp-eager runtime is required for NEML2 models hosted inside a MOOSE application as Python modules, which are imported via [!param](/NEML2/load) (only valid with `eager = true`).

[!param](/NEML2/input_types) is a list of enums denoting the type of the MOOSE data structure used to hold the input variables. The following enums are supported

- `TIME`: Simulation time.
- `SCALAR`: The input variables are retrieved from a scalar variable and broadcast to all quadrature points.
- `FUNCTION`: The input variables are retrieved from a function evaluated at each quadrature points.
- `VARIABLE`: The input variables are retrieved from (auxiliary) variables interpolated at each quadrature point.
- `MATERIAL`: The input variables are retrieved from material properties stored at each quadrature point.

All NEML2 input variables are automatically retrieved from the host MOOSE simulation. Quantities with the same name as each input variable are retrieved. An error is raised if ambiguity exists, in which case [!param](/NEML2/input_types) and [!param](/NEML2/inputs) can be used to explicitly specify the type of quantities to be retrieved.

All NEML2 output variables are retrieved and stored as MOOSE material properties after each evaluation, unless [!param](/NEML2/auto_output) is set to `false`.

For stateful variables, i.e., input variables needing values from previous time steps (usually with suffix `~N` with `N` being the number of steps backward in time), the corresponding MOOSE quantities from previous time steps are automatically retrieved. The advance of stateful variables is managed by the MOOSE native material system, unless [!param](/NEML2/manage_state_advance) is set to true, in which case NEML2 handles the storage and advance of stateful variables. Note that currently `manage_state_advance = true` is not compatible with mesh change events.

It is worth noting that for [!param](/NEML2/derivatives) and [!param](/NEML2/parameter_derivatives), a pair of names must be specified for each entry. The first name in the pair denotes the quantity (NEML2 output variable) to take derivative of, and the second name in the pair denotes the quantity (NEML2 input variable or model parameter) to take derivative with respect to. Pairs are delimited by `;`.

## Sub-batched variables id=sub_batch

A NEML2 variable can hold several values of its base type at each quadrature point, e.g. one per slip system or per size bin, called *sites* here. Such a variable is a `RealEigenVector` in MOOSE: all components of the first site, then all components of the second, and so on. An input is read from the array variable of the same name if there is one, and from a material property otherwise.

With the cpp-eager runtime, the NEML2 input file must declare the number of sites in `[Settings]/example_batch_shape`.

Sub-batched variables can be evaluated in the volume, on boundaries and on interfaces, where each side reads its own values. They are not supported with Kokkos, and the action stops with an error.

The type of a derivative follows from how the sites are coupled:

| Output | Input | Sites | MOOSE type |
| :----- | :---- | :---- | :--------- |
| one value per site | one value per site | independent | `RealEigenVector`, the diagonal |
| any other | any other | independent | `BlockDiagonalMatrix`, one block per site |
| per site | not sub-batched | | `RealEigenMatrix`, or `RealEigenVector` if the input is a scalar |
| any | per site | coupled | `RealEigenMatrix`, or `RealEigenVector` if the output is a single scalar |

A `BlockDiagonalMatrix` stores only the blocks. MOOSE's array kernels do not accept it, and stop with an error if given one. A kernel that uses it requests a material property of that type and can

- work with one block at a time (`block(i)`), as `ArraySiteFluxDivergence` in the test application does for the diffusion of several species, or
- multiply it by a vector (`operator*`), or
- form the full matrix (`dense()`), as `ArrayMaterialPropertySource` in the test application does because the Jacobian of an array kernel is a full matrix.

## Inspect NEML2 information

The command-line option `--parse-neml2-only` can be used to inspect the NEML2 material model *without* running the entire simulation, i.e.

```bash
my-app-opt -i input.i --parse-neml2-only
```

## Work scheduling and dispatching

NEML2 evaluation maps naturally onto MOOSE's MPI domain decomposition: each MPI rank evaluates the batch of quadrature points it owns. With the cpp-aoti runtime, [!param](/NEML2/device) takes a list of devices and the work is dispatched with NEML2's MPI scheduler, which round-robins the device list over the MPI ranks on each node:

- one device per rank when the rank and device counts match,
- device sharing when there are more ranks than devices,
- an error when there are fewer ranks than devices (idle devices are disallowed).

A single `cpu` entry (the default) sends every rank's local batch to the CPU. To drive several GPUs, list them, e.g. `device = 'cuda:0 cuda:1 cuda:2 cuda:3'`. [!param](/NEML2/device_batch) optionally sets a per-device chunk size along the leading batch axis (`0`, the default, runs the whole local batch at once); it must have length 1 (broadcast to all devices) or the same length as [!param](/NEML2/device).

The cpp-eager runtime does not dispatch; it pins the model to the first entry of [!param](/NEML2/device).

!alert tip
For more information on NEML2's schedulers and dispatchers, please refer to the [NEML2 documentation](https://applied-material-modeling.github.io/neml2/system-schedulers.html).

!syntax parameters /NEML2/NEML2ActionCommon id=syntax-list
                                            heading=Common parameters
                                            heading-level=2

!syntax parameters /NEML2/NEML2Action id=syntax-list
                                            heading=Sub-block parameters
                                            heading-level=2

!if-end!

!else

!include neml2/neml2_warning.md
