"""Compare MOOSE Cartesian control values with the independent Python equilibrium solve."""

import argparse
import csv
import sys
from itertools import permutations, product
from unittest.mock import patch
from pathlib import Path

import numpy as np


def physical_model(mesh, directory):
    """Use the independent Cartesian assembler with libMesh SIXTH integration."""
    import mechanics

    lines = (directory / "physical.msh").read_text().splitlines()
    a, b = lines.index("$Nodes") + 2, lines.index("$EndNodes")
    nodes = {
        int(v[0]): [float(v[1]), float(v[2])]
        for v in (line.split() for line in lines[a:b])
    }
    a, b = lines.index("$Elements") + 2, lines.index("$EndElements")
    bary, weights = [], []
    # libMesh QGauss SIXTH triangle, three Dunavant barycentric orbits.
    for alpha, beta, weight in [
        (0.24928674517091042, None, 0.05839313786318968),
        (0.06308901449150223, None, 0.02542245318510341),
        (0.3103524510337844, 0.6365024991213986, 0.04142553780918679),
    ]:
        beta = alpha if beta is None else beta
        orbit = sorted(set(permutations((alpha, beta, 1 - alpha - beta))))
        bary.extend(orbit)
        weights.extend([weight] * len(orbit))
    bary, weights = np.array(bary), np.array(weights)
    groups = {}
    for line in lines[a:b]:
        row = list(map(int, line.split()))
        if row[1] != 9:
            continue
        vi = 3 + row[2]
        v = np.array([nodes[idx] for idx in row[vi : vi + 3]])
        ij = tuple(np.floor(v.mean(axis=0) * mesh.n).astype(int))
        polygon = mesh.cells[(*ij, row[3] - 1)].polygon
        groups.setdefault(id(polygon), []).append(
            (bary @ v, weights * abs(np.linalg.det(v[1:] - v[0])))
        )

    def quadrature(poly, order):
        return tuple(np.concatenate(parts) for parts in zip(*groups[id(poly)]))

    # Only replace the integration rule while constructing the external reference.
    # The trial fields, extension, stress, nonlinear residual and solver stay independent.
    with patch.object(mechanics, "polygon_rule", quadrature):
        return mechanics.Model(mesh, 4, 0.45)


def read_controls(mesh, directory):
    from geometry import CORNERS, grain

    n, multiple = mesh.n, mesh.multi
    indices = {}
    for ij in product(range(n), repeat=2):
        g = grain(*((np.asarray(ij) + 0.5) / n), multiple)
        for i, j in CORNERS + ij:
            key = (g, i, j)
            indices.setdefault(key, len(indices))
    actual = np.full((len(mesh.points), 2), np.nan)
    for g in range(3 if multiple else 2):
        paths = list(directory.glob(f"*controls{g + 1}_0001.csv"))
        if len(paths) != 1:
            raise ValueError(
                f"expected one final control sample for grain {g + 1}: {paths}"
            )
        with paths[0].open() as f:
            for row in csv.DictReader(f):
                x, y = (float(row[a]) for a in ("x", "y"))
                idx = indices[g, round(x * n), round(y * n)]
                np.testing.assert_allclose(mesh.points[idx], [x, y], rtol=0, atol=1e-13)
                if np.isfinite(actual[idx]).any():
                    raise ValueError(f"duplicate control {idx}")
                actual[idx] = [float(row["ux"]), float(row["uy"])]
    if not np.isfinite(actual).all():
        raise ValueError("missing or nonfinite MOOSE displacement coefficients")
    return actual


def compare(reference, directory, n, multiple, finite, project, order):
    sys.path.insert(0, str(reference.resolve()))
    from geometry import Mesh
    from mechanics import Model

    mesh = Mesh(n, multiple, False)
    model = (
        physical_model(mesh, directory) if order is None else Model(mesh, order, 0.45)
    )
    expected, reaction, iterations, _ = model.solve(finite, project)
    actual = read_controls(mesh, directory)
    r = model.residual(actual, finite, project)
    print(f"independent coefficients {actual.size}")
    print(
        f"relative coefficient difference {np.linalg.norm(actual - expected) / np.linalg.norm(expected):.12g}"
    )
    print(
        f"Python free residual at MOOSE solution / reaction {np.linalg.norm(r.ravel()[model.free]) / np.linalg.norm(reaction):.12g}"
    )
    print(f"Python right support reaction {reaction}; Newton steps {iterations}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "reference", type=Path, help="directory containing geometry.py and mechanics.py"
    )
    parser.add_argument(
        "directory", type=Path, help="directory containing MOOSE control CSV files"
    )
    parser.add_argument("--n", type=int, required=True)
    parser.add_argument("--multiple", action="store_true")
    parser.add_argument("--finite", action="store_true")
    parser.add_argument("--project", action="store_true")
    parser.add_argument(
        "--order",
        type=int,
        help="use independent Duffy integration instead of matched MOOSE quadrature",
    )
    args = parser.parse_args()
    compare(
        args.reference,
        args.directory,
        args.n,
        args.multiple,
        args.finite,
        args.project,
        args.order,
    )
