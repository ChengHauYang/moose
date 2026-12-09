"""Prepare the two-dimensional physical-integration benchmark for MOOSE."""

import argparse
from pathlib import Path

from make_planar_meshes import make_meshes


def prepare(directory, n, multiple, finite, project, kokkos):
    make_meshes(n, multiple, directory)
    text = Path(__file__).with_name("elastic.i").read_text()
    options = {}
    if finite:
        options.update(strain="FINITE", finite="true", rx="0.16", ry="0.06")
    if project:
        options["project"] = "true"
    if kokkos:
        text = text.replace("inactive = ShiftedCohesiveZone", "inactive = CohesiveZone")
        options.update(
            bulk_kernel="KokkosSCZMPhysicalElasticity",
            spring_material="KokkosPureElasticTractionSeparation",
            dirichlet="KokkosDirichletBC",
        )
    if not multiple:
        options.update(grains="'1 2'", contacts="Block1_Block2")
        text = text.replace("[Kernels]\n", "[Kernels]\n  inactive = 'ux3 uy3'\n")
        text = text.replace(
            "[VectorPostprocessors]\n",
            "[VectorPostprocessors]\n  inactive = 'controls3'\n",
        )
    lines = []
    for line in text.splitlines():
        key = line.split(" = ", 1)[0]
        lines.append(f"{key} = {options[key]}" if key in options else line)
    (directory / "case.i").write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--n", type=int, required=True)
    parser.add_argument("--multiple", action="store_true")
    parser.add_argument("--finite", action="store_true")
    parser.add_argument("--project", action="store_true")
    parser.add_argument("--kokkos", action="store_true")
    args = parser.parse_args()
    if args.n < 4 or args.n % 2:
        parser.error("use an even number of cells per side, at least four")
    prepare(args.output, args.n, args.multiple, args.finite, args.project, args.kokkos)
