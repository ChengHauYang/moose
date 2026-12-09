"""Generate unfitted TRI3/TET4 master meshes and physical integration data."""

import argparse
from itertools import combinations, permutations, product
from pathlib import Path

import numpy as np
from prepare_hex8 import clip, clip_polytope, polygon_rule, rule


def prepare(directory, dim):
    """Write grainwise masters, element maps, and positive physical quadrature."""
    directory.mkdir(parents=True, exist_ok=True)
    # Perturb the interior node to exercise physical mappings on a nonuniform mesh.
    resolution = 3
    lattice = list(product(range(resolution + 1), repeat=dim))
    coordinates = np.pad(np.array(lattice, float) / resolution, ((0, 0), (0, 3 - dim)))
    coords = dict(zip(lattice, coordinates))
    coords[(1,) * dim][:dim] += np.array([0.047, -0.038, 0.029])[:dim]
    plane = 0.43
    axis = np.array([1.0, 0.0, 0.0])
    edges = list(combinations(range(dim + 1), 2))
    faces = list(combinations(range(dim + 1), dim))

    cells = []
    masters = {}
    roots = [[], []]
    for cell in product(range(resolution), repeat=dim):
        for order in permutations(range(dim)):
            steps = np.eye(dim, dtype=int)[list(order)]
            keys = list(
                map(
                    tuple,
                    np.array(cell)
                    + np.vstack((np.zeros(dim, int), steps.cumsum(axis=0))),
                )
            )
            vertices = np.array([coords[k] for k in keys])
            if np.linalg.det((vertices[1:] - vertices[0])[:, :dim]) < 0:
                keys[-1], keys[-2] = keys[-2], keys[-1]
                vertices[[-1, -2]] = vertices[[-2, -1]]
            grain = int(vertices[:, 0].mean() > plane)
            roots[grain].append((keys, vertices))
            numbers = [masters.setdefault((grain, k), len(masters)) for k in keys]
            cells.append((keys, vertices, grain, numbers))

    with (directory / "masters.msh").open("w") as f:
        print(f"$MeshFormat\n2.2 0 8\n$EndMeshFormat\n$Nodes\n{len(masters)}", file=f)
        for (_, key), index in masters.items():
            print(index + 1, *coords[key], file=f)
        boundary = []
        for _, vertices, _, numbers in cells:
            for face in faces:
                x = vertices[list(face), 0]
                if np.all(x == 0) or np.all(x == 1):
                    boundary.append(
                        (14 if x[0] == 0 else 12, np.array(numbers)[list(face)])
                    )
        print(f"$EndNodes\n$Elements\n{len(cells) + len(boundary)}", file=f)
        for i, (_, _, grain, numbers) in enumerate(cells, 1):
            print(
                i,
                2 if dim == 2 else 4,
                2,
                grain + 1,
                grain + 1,
                *(np.array(numbers) + 1),
                file=f,
            )
        for i, (bid, numbers) in enumerate(boundary, len(cells) + 1):
            print(i, 1 if dim == 2 else 2, 2, bid, bid, *(numbers + 1), file=f)
        print("$EndElements", file=f)

    def extension(keys, grain):
        rows = []
        for key in keys:
            if (grain, key) in masters:
                rows.append({masters[grain, key]: 1.0})
                continue
            point = coords[key]
            root, v = min(
                roots[grain], key=lambda r: np.linalg.norm(r[1].mean(axis=0) - point)
            )
            xi = np.linalg.solve((v[1:, :dim] - v[0, :dim]).T, point[:dim] - v[0, :dim])
            coefficients = np.r_[1 - xi.sum(), xi]
            np.testing.assert_allclose(coefficients @ v, point, atol=1e-13, rtol=0)
            rows.append({masters[grain, k]: a for k, a in zip(root, coefficients) if a})
        cols = sorted(set().union(*rows))
        return cols, [[row.get(j, 0) for j in cols] for row in rows]

    q, w = rule(2, 2)
    s, sw = rule(2, 1)
    if dim == 3:
        tq, tw = rule(2, 3)
        a, b, c = tq.T
        tet_points = np.stack((a, (1 - a) * b, (1 - a) * (1 - b) * c), axis=1)
        tet_weights = tw * (1 - a) ** 2 * (1 - b)

    volumes = np.zeros(2)
    area = 0.0
    with (directory / "physical.dat").open("w") as f:
        print("SCZM_PHYSICAL_V1", dim, len(masters), len(cells), file=f)
        for g, key in masters:
            print(g + 1, *coords[key], file=f)
        for _, vertices, _, _ in cells:
            print("TRI3" if dim == 2 else "TET4", *vertices.ravel(), file=f)

        def record(owner, other, cell, keys, points, weights, normal):
            print(owner + 1, other + 1, cell, cell, len(weights), *normal, file=f)
            for grain in (owner, other) if other >= 0 else (owner,):
                cols, weights_e = extension(keys, grain)
                print(len(cols), *cols, file=f)
                np.savetxt(f, weights_e, fmt="%.17g")
            np.savetxt(f, np.column_stack((points, weights)), fmt="%.17g")

        for cell, (keys, v, _, _) in enumerate(cells):
            for grain, sign in enumerate((1, -1)):
                if dim == 2:
                    pts, weights = polygon_rule(
                        clip(v, sign * axis, sign * plane), q, w
                    )
                else:
                    clipped = clip_polytope(v, faces, [(sign * axis, sign * plane)])
                    if not clipped:
                        continue
                    center = np.concatenate([p for p, _ in clipped]).mean(axis=0)
                    pts, weights = [], []
                    for face, face_tag in clipped:
                        for i in range(1, len(face) - 1):
                            D = face[[0, i, i + 1]] - center
                            jac = abs(np.linalg.det(D))
                            if jac > 0:
                                pts.append(center + tet_points @ D)
                                weights.append(jac * tet_weights)
                        if grain == 0 and face_tag == 0:
                            p, wt = polygon_rule(face, q, w)
                            area += sum(a.sum() for a in wt)
                            record(
                                0,
                                1,
                                cell,
                                keys,
                                np.concatenate(p),
                                np.concatenate(wt),
                                axis,
                            )
                if weights:
                    weight = np.concatenate(weights)
                    volumes[grain] += weight.sum()
                    record(
                        grain, -1, cell, keys, np.concatenate(pts), weight, (0, 0, 0)
                    )
            if dim == 2:
                on_plane = [
                    v[i] + (plane - v[i, 0]) / (v[j, 0] - v[i, 0]) * (v[j] - v[i])
                    for i, j in edges
                    if (v[i, 0] - plane) * (v[j, 0] - plane) < 0
                ]
                if on_plane:
                    a, b = on_plane
                    length = np.linalg.norm(b - a)
                    record(0, 1, cell, keys, a + s * (b - a), sw * length, axis)
                    area += length
        print("END", file=f)
    # The plane splits a unit square or cube into two known volumes.
    np.testing.assert_allclose(volumes, [plane, 1 - plane], atol=2e-14, rtol=0)
    np.testing.assert_allclose(area, 1, atol=2e-14, rtol=0)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--dim", type=int, choices=(2, 3), required=True)
    args = parser.parse_args()
    prepare(args.directory, args.dim)
