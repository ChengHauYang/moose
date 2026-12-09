"""Check the three-grain HEX8 master residual and loaded tangent against physical virtual work."""

import argparse
from contextlib import contextmanager
from io import StringIO
from pathlib import Path
import re
import numpy as np
from scipy.io import netcdf_file
from scipy.sparse import coo_matrix


def basis(element, vertices, points, dim):
    if element == "HEX8":
        from prepare_hex8 import shape

        axes = vertices[[1, 3, 4]] - vertices[0]
        inverse = np.linalg.inv(axes)
        values, gradients = shape((points - vertices[0]) @ inverse)
        return values, gradients @ inverse.T
    assert element in ("TRI3", "TET4")
    inverse = np.linalg.inv((vertices[1:] - vertices[0])[:, :dim])
    xi = (points - vertices[0])[:, :dim] @ inverse
    values = np.column_stack((1 - xi.sum(axis=1), xi))
    gradients = np.vstack((-inverse.T.sum(axis=0), inverse.T))
    gradients = np.pad(gradients, ((0, 0), (0, 3 - dim)))
    return values, np.broadcast_to(gradients, (len(points), *gradients.shape))


def geometry(path):
    patches = []
    with path.open() as stream:
        magic, dim, size, nparents = next(stream).split()
        assert magic == "SCZM_PHYSICAL_V1"
        dim = int(dim)
        master = np.array([next(stream).split() for _ in range(int(size))], float)
        parents = []
        for _ in range(int(nparents)):
            name, *coords = next(stream).split()
            parents.append((name, np.array(coords, float).reshape(-1, 3)))
        for line in stream:
            if line.strip() == "END":
                break
            g, other, minus, plus, nq, *normal = line.split()
            parents_used = (int(minus), int(plus)) if int(other) else (int(minus),)
            sides = []
            for index in parents_used:
                _, *cols = map(int, next(stream).split())
                elem, vertices = parents[index]
                E = np.loadtxt([next(stream) for _ in vertices], ndmin=2)
                sides.append((cols, E))
            qp = np.loadtxt([next(stream) for _ in range(int(nq))], ndmin=2)
            basis_data = [basis(*parents[i], qp[:, :3], dim) for i in parents_used]
            patches.append((sides, basis_data, qp[:, 3], np.array(normal, float)))
    return dim, master, patches


def residual(u, patches, finite, project, nu=0.45):
    dim = u.shape[1]
    u = np.pad(u, ((0, 0), (0, 3 - dim)))
    result = np.zeros_like(u)
    eye = np.eye(3)
    E, kn, kt = 10, 12, 7
    mu, lam = E / (2 * (1 + nu)), E * nu / ((1 + nu) * (1 - 2 * nu))
    for sides, basis_data, w, n in patches:
        nodal = [C @ u[ids] for ids, C in sides]
        H = [np.einsum("ai,qaj->qij", c, G) for c, (_, G) in zip(nodal, basis_data)]
        if len(sides) == 1:
            _, G = basis_data[0]
            if finite:
                F = eye + H[0]
                det = np.linalg.det(F)
                F_invT = np.linalg.inv(F).transpose(0, 2, 1)
                if project:
                    M = np.average(F, axis=0, weights=w)
                    jm = np.linalg.det(M)
                    alpha2 = (jm / det) ** (2 / 3)
                    q = mu * alpha2 * (F**2).sum(axis=(1, 2)) / 3
                    P = (mu * alpha2)[:, None, None] * F - q[:, None, None] * F_invT
                    P += (
                        np.average(q, weights=w) + lam * np.log(jm) - mu
                    ) * np.linalg.inv(M).T
                else:
                    P = mu * F + (lam * np.log(det) - mu)[:, None, None] * F_invT
            else:
                h = H[0]
                tr = np.trace(h, axis1=1, axis2=2)
                pressure = (
                    (lam + 2 * mu / 3) * np.average(tr, weights=w) - 2 * mu / 3 * tr
                    if project
                    else lam * tr
                )
                P = mu * (h + h.transpose(0, 2, 1)) + pressure[:, None, None] * eye
            force = np.einsum("q,qij,qaj->ai", w, P, G)
            ids, C = sides[0]
            result[ids] += C.T @ force
        else:
            gap = basis_data[1][0] @ nodal[1] - basis_data[0][0] @ nodal[0]
            if finite:
                F = eye + (H[0] + H[1]) / 2
                left, _, right = np.linalg.svd(F)
                axis = left @ right @ n
                area = np.linalg.norm(
                    np.linalg.det(F)[:, None]
                    * (np.linalg.inv(F).transpose(0, 2, 1) @ n),
                    axis=1,
                )
            else:
                axis, area = n, 1
            t = kt * gap + (kn - kt) * (gap * axis).sum(axis=1)[:, None] * axis
            for sign, (ids, C), (N, _) in zip((-1, 1), sides, basis_data):
                result[ids] += sign * C.T @ (N.T @ ((w * area)[:, None] * t))
    return result[:, :dim]


@contextmanager
def exodus_arrays(path):
    # Exodus classic and Exodus/HDF5 store identical connectivity and nodal variable arrays.
    with path.open("rb") as f:
        hdf = f.read(4) == b"\x89HDF"
    if hdf:
        import h5py

        source = h5py.File(path, "r")
        db = source
    else:
        source = netcdf_file(path, "r", mmap=False)
        db = source.variables
    with source:
        yield db


def read_solution(path, dim, masters, step=-1):
    with exodus_arrays(path) as db:
        coord = (
            np.asarray(db["coord"][:]).T
            if "coord" in db
            else np.stack([db["coord" + i][:] for i in "xyz"[:dim]], axis=1)
        )
        coord = np.pad(coord, ((0, 0), (0, 3 - dim)))
        node = {}
        for block, grain in enumerate(db["eb_prop1"][:], 1):
            for idx in np.unique(db[f"connect{block}"][:]) - 1:
                node[(grain, *coord[idx])] = idx
        perm = [node[tuple(m)] for m in masters]
        names = [
            row.tobytes().split(b"\0")[0].decode() for row in db["name_nod_var"][:]
        ]
        return np.stack(
            [
                db[f"vals_nod_var{names.index(v) + 1}"][step][perm]
                for v in ("ux", "uy", "uz")[:dim]
            ],
            axis=1,
        )


def blocks(path):
    return [
        np.loadtxt(StringIO(s))
        for s in re.findall(r"= \[\n(.*?)\n[ \t]*\];", path.read_text(), re.S)
    ]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument(
        "--prefix",
        help="Exodus file base and prefix for the three PETSc monitor files.",
    )
    parser.add_argument("--nu", type=float, default=0.45)
    parser.add_argument(
        "--last-step",
        action="store_true",
        help="Check the final loaded Newton step of a ramp.",
    )
    parser.add_argument("--small", action="store_true")
    parser.add_argument("--unprojected", action="store_true")
    parser.add_argument(
        "--gold",
        type=Path,
        help="Displacement masters from the original HEX8 assembly.",
    )
    args = parser.parse_args()
    base = args.directory
    dim, master, patches = geometry(base / "physical.dat")
    prefix = f"{args.prefix}_" if args.prefix else ""
    u = read_solution(base / f"{args.prefix or 'elastic_out'}.e", dim, master)
    right = master[:, 1] == 1
    free = np.repeat((master[:, 1] != 0) & ~right, dim)
    if args.gold:
        expected = np.loadtxt(args.gold, delimiter=",", skiprows=1)
        difference = np.linalg.norm(u - expected) / np.linalg.norm(expected)
        print(f"Original HEX8 master displacement relative difference {difference:.3e}")
        assert difference < 1e-9
    evaluate = lambda v: residual(
        v, patches, not args.small, not args.unprojected, args.nu
    ).ravel()
    final = evaluate(u)
    reaction = np.linalg.norm(final.reshape(-1, dim)[right].sum(axis=0))
    equilibrium = np.linalg.norm(final[free]) / reaction
    print(
        f"free residual / reaction {equilibrium:.3e}; right reaction norm {reaction:.12g}"
    )
    # Newton's relative residual tolerance in elastic.i is 1e-11.
    assert equilibrium < 1e-9
    states = blocks(base / f"{prefix}iterates.m")
    # Distinct loaded interior coefficients identify the PETSc permutation independently.
    matches = np.isclose(
        states[-1][None, :], u.ravel()[free, None], rtol=1e-10, atol=2e-13
    )
    assert np.all(matches.sum(axis=1) == 1)
    ids = matches.argmax(axis=1)
    assert len(np.unique(ids)) == len(ids)
    # Small strain converges in one Newton step. Its tangent is independent of displacement.
    iteration = min(1, len(blocks(base / f"{prefix}tangents.m")) - 1)
    matrix_iteration = iteration
    if args.last_step:
        iteration, matrix_iteration = -2, -1
    v = u.copy()
    v.flat[np.flatnonzero(free)] = states[iteration][ids]
    rp = evaluate(v)[free]
    rn = blocks(base / f"{prefix}residual.m")[iteration][ids]
    row, col, entry = blocks(base / f"{prefix}tangents.m")[matrix_iteration].T
    matrix = (
        coo_matrix(
            (entry, (row.astype(int) - 1, col.astype(int) - 1)), shape=(u.size, u.size)
        )
        .tocsr()[ids][:, ids]
        .toarray()
    )
    err_r = np.linalg.norm(rn - rp) / reaction
    # Centered directional differences balance O(h^2) truncation with O(eps/h) roundoff.
    rng = np.random.default_rng(371)
    errors = []
    for _ in range(3):
        direction = np.zeros_like(v)
        direction.flat[np.flatnonzero(free)] = rng.normal(size=len(ids))
        direction /= np.linalg.norm(direction)
        step = np.cbrt(np.finfo(float).eps)
        derivative = (evaluate(v + step * direction) - evaluate(v - step * direction))[
            free
        ] / (2 * step)
        errors.append(
            np.linalg.norm(matrix @ direction.ravel()[free] - derivative)
            / np.linalg.norm(derivative)
        )
    print(
        f"loaded residual difference / reaction {err_r:.3e}; max relative Jv difference {max(errors):.3e}"
    )
    assert err_r < 1e-9 and max(errors) < 1e-7


if __name__ == "__main__":
    main()
