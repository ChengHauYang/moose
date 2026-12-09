"""Measure the native and independent Cartesian/fitted solves on common physical domains."""

import argparse
import csv
from itertools import product
from pathlib import Path
import re
import sys

import numpy as np

from compare_controls import physical_model, read_controls


def nested_fitted_overlay(coarse, fine):
    from types import SimpleNamespace
    from geometry import polygon_rule, surface_patches
    from mechanics import ShapeRows

    stride, rem = divmod(fine.n, coarse.n)
    if rem:
        raise ValueError("fitted reference must be a nested refinement")
    rows = [ShapeRows(), ShapeRows()]
    weights = []
    for (i, j, g), cell in fine.cells.items():
        points, w = polygon_rule(cell.polygon, 3)
        parent = coarse.cells[i // stride, j // stride, g]
        for row, piece in zip(rows, (parent, cell)):
            row.add(len(weights), piece.ids, piece.basis(points)[0])
        weights.extend(w)
    pair = (coarse, fine)
    return SimpleNamespace(
        meshes=pair,
        w=np.array(weights),
        patches=list(surface_patches(pair, 3)),
        values=[r.matrix(len(weights), len(m.points)) for r, m in zip(rows, pair)],
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "reference", type=Path, help="existing Python grid_comparison directory"
    )
    parser.add_argument("study", type=Path, help="output directory of run_study.py")
    parser.add_argument("--levels", type=int, nargs="+", default=[4, 8, 16, 32])
    parser.add_argument("--reference-n", type=int, default=64)
    parser.add_argument("--backends", nargs="+", default=["cpu", "kokkos"])
    args = parser.parse_args()
    sys.path[:0] = [
        str(args.reference.resolve()),
        str((args.reference / "convergence").resolve()),
    ]
    from geometry import Mesh
    from mechanics import Model
    from compare import Comparison
    from measure import measure

    modes = list(product((False, True), repeat=2))
    with (
        (args.study / "errors.csv").open("w", newline="") as fe,
        (args.study / "equilibrium.csv").open("w", newline="") as fs,
    ):
        errors, solves = csv.writer(fe), csv.writer(fs)
        errors.writerow(
            [
                "case",
                "n",
                "reference_n",
                "method",
                "quantity",
                "domain",
                "L2_error",
                "L2_reference",
                "relative_L2",
            ]
        )
        solves.writerow(
            [
                "case",
                "n",
                "method",
                "iterations",
                "right_Rx",
                "right_Ry",
                "relative_reaction_to_matched_python",
                "relative_controls_to_matched_python",
                "matched_python_free_residual_over_reaction",
            ]
        )
        for multi in (False, True):
            reference = Mesh(args.reference_n, multi, True)
            fine = Model(reference, 3, 0.45)
            exact = {mode: fine.solve(*mode)[0] for mode in modes}
            for n in args.levels:
                cart = Mesh(n, multi, False)
                fitted = Mesh(n, multi, True)
                conformal = Model(fitted, 3, 0.45)
                cart_overlay = Comparison(cart, reference, 3)
                fitted_overlay = nested_fitted_overlay(fitted, reference)
                first = args.study / args.backends[0] / f"n{n}" / f"case{1 + 4 * multi}"
                matched = physical_model(cart, first)
                for idx, mode in enumerate(modes):
                    finite, projected = mode
                    case = 1 + 4 * multi + idx
                    py, rx, nit, res = matched.solve(*mode)
                    coarse, fr, fi, fres = conformal.solve(*mode)
                    fields = [
                        ("python", py, cart_overlay),
                        ("fitted", coarse, fitted_overlay),
                    ]
                    solves.writerow(
                        [
                            case,
                            n,
                            "python",
                            nit,
                            *rx,
                            0,
                            0,
                            np.linalg.norm(
                                matched.residual(py, *mode).ravel()[matched.free]
                            )
                            / np.linalg.norm(rx),
                        ]
                    )
                    solves.writerow([case, n, "fitted", fi, *fr, "", "", ""])
                    for backend in args.backends:
                        path = args.study / backend / f"n{n}" / f"case{case}"
                        log = (path / "solve.log").read_text()
                        if "Solve Converged!" not in log:
                            raise RuntimeError(f"incomplete solve: {path}")
                        steps = int(re.findall(r"(\d+) Nonlinear \|R\|", log)[-1])
                        with (path / "case_out.csv").open() as f:
                            row = list(csv.DictReader(f))[-1]
                        if float(row["time"]) != 1:
                            raise RuntimeError(f"incomplete postprocessing: {path}")
                        r = np.array(
                            [float(row["reaction_x"]), float(row["reaction_y"])]
                        )
                        u = read_controls(cart, path)
                        residual = np.linalg.norm(
                            matched.residual(u, *mode).ravel()[matched.free]
                        ) / np.linalg.norm(rx)
                        solves.writerow(
                            [
                                case,
                                n,
                                backend,
                                steps,
                                *r,
                                np.linalg.norm(r - rx) / np.linalg.norm(rx),
                                np.linalg.norm(u - py) / np.linalg.norm(py),
                                residual,
                            ]
                        )
                        fields.append((backend, u, cart_overlay))
                    for name, u, overlay in fields:
                        for kind, domain, diff, ref in measure(
                            overlay, (u, exact[mode]), finite, 12.0
                        ):
                            errors.writerow(
                                [
                                    case,
                                    n,
                                    args.reference_n,
                                    name,
                                    kind,
                                    domain,
                                    diff,
                                    ref,
                                    diff / ref,
                                ]
                            )
                fe.flush()
                fs.flush()
                print(f"multiple={multi} n={n}", flush=True)


if __name__ == "__main__":
    main()
