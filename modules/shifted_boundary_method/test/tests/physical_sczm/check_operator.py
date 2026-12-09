"""Compare native PETSc free-control residual and Jacobian with the matched Python operator."""

import argparse
from io import StringIO
import json
from pathlib import Path
import re
import sys

import numpy as np
from scipy.sparse import coo_matrix

from compare_controls import physical_model, read_controls


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument(
        "directory",
        type=Path,
        help="loaded N=4 three-grain finite/F-bar PETSc and DOFMap outputs",
    )
    args = parser.parse_args()
    sys.path.insert(0, str(args.reference.resolve()))
    from geometry import Mesh

    base = args.directory
    mesh = Mesh(4, True, False)
    model = physical_model(mesh, base)
    samples = read_controls(mesh, base)

    def blocks(name):
        return [
            np.loadtxt(StringIO(txt))
            for txt in re.findall(r"= \[\n(.*?)\n\];", (base / name).read_text(), re.S)
        ]

    it = blocks("iterates.m")
    residual = blocks("residual.m")
    mats = blocks("tangents.m")
    meta = json.loads((base / "dofs.json").read_text())
    free = model.free
    ids = []
    # The DOFMap identifies the control block, but reports its DOFs as an unordered
    # set. Identify the permutation from distinct, sampled final interior values.
    for j in free:
        var = meta["vars"][j % 2]
        assert var["name"] == ("ux", "uy")[j % 2]
        candidates = next(item["dofs"] for item in var["subdomains"] if item["id"] == 4)
        hits = np.isclose(it[-1][candidates], samples.flat[j], rtol=5e-13, atol=1e-15)
        if hits.sum() != 1:
            raise ValueError("ambiguous Cartesian control permutation")
        ids.append(np.array(candidates)[hits][0])
    if len(set(ids)) != len(free):
        raise ValueError("non-bijective control permutation")
    state = samples.copy()
    state.flat[free] = it[1][ids]
    rp = model.residual(state, True, True).ravel()[free]
    rn = residual[1][ids]
    i, j, values = mats[1].T
    kn = (
        coo_matrix(
            (values, (i.astype(int) - 1, j.astype(int) - 1)), shape=(meta["ndof"],) * 2
        )
        .tocsr()[ids][:, ids]
        .toarray()
    )
    cols = []
    for j in free:
        u = state.astype(complex)
        u.flat[j] += 1e-24j
        cols.append(model.residual(u, True, True).imag.ravel()[free] / 1e-24)
    kp = np.array(cols).T
    for label, actual, ref in [("R", rn, rp), ("K", kn, kp)]:
        error = np.linalg.norm(actual - ref) / np.linalg.norm(ref)
        print(f"loaded free-control {label} relative difference {error:.3e}")
        # Both assemblies use the same physical rule. The bound covers floating-point
        # accumulation, TRI6 extraction and the decimal round trip of the sampled state.
        if error > 1e-10:
            raise ArithmeticError(f"{label} mismatch: {error}")


if __name__ == "__main__":
    main()
