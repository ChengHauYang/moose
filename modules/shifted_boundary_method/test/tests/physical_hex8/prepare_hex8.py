"""Precompute master stencils at physical quadrature points on a three-grain Cartesian grid."""

import argparse
from itertools import product
from pathlib import Path
import numpy as np
from numpy.polynomial.legendre import leggauss

# Gmsh HEX8 vertex order. Nodes with the same coordinates in different grains are independent.
CORNERS = np.array(
    [
        (0, 0, 0),
        (1, 0, 0),
        (1, 1, 0),
        (0, 1, 0),
        (0, 0, 1),
        (1, 0, 1),
        (1, 1, 1),
        (0, 1, 1),
    ]
)
CUT = np.array([1.0, -0.24, -0.18])
TRIPLE = 0.53


def rule(order, dimension):
    x, w = leggauss(order)
    ids = np.array(list(product(range(order), repeat=dimension)))
    return (x[ids] + 1) / 2, np.prod(w[ids] / 2, axis=1)


def shape(q):
    t = np.where(CORNERS, q[:, None, :], 1 - q[:, None, :])
    g = np.stack(
        [
            (2 * CORNERS[:, d] - 1) * t[:, :, (d + 1) % 3] * t[:, :, (d + 2) % 3]
            for d in range(3)
        ],
        axis=2,
    )
    return t.prod(axis=2), g


def clip(poly, normal, c):
    """Clip a convex oriented polygon to normal.X <= c."""
    out = []
    for a, b in zip(poly, np.roll(poly, -1, axis=0)):
        da, db = normal @ a - c, normal @ b - c
        if da <= 0:
            out.append(a)
        if da * db < 0:
            out.append(a + (da / (da - db)) * (b - a))
    return np.array(out)


def polygon_rule(vertices, q, w):
    p = []
    weights = []
    for i in range(1, len(vertices) - 1):
        a, b, c = vertices[[0, i, i + 1]]
        area = np.linalg.norm(np.cross(b - a, c - a))
        if area:
            p.append(
                a
                + (b - a) * q[:, 0, None]
                + (c - a) * ((1 - q[:, 0]) * q[:, 1])[:, None]
            )
            weights.append(w * area * (1 - q[:, 0]))
    return p, weights


def polytope(ij, n, planes):
    """Build bounded reference faces, with each physical plane clipped to this cell."""
    faces = (
        [0, 1, 2, 3],
        [4, 5, 6, 7],
        [0, 1, 5, 4],
        [3, 2, 6, 7],
        [0, 3, 7, 4],
        [1, 2, 6, 5],
    )
    return clip_polytope((ij + CORNERS) / n, faces, planes)


def clip_polytope(v, face_indices, planes):
    if any(np.all(v @ normal >= c) for normal, c in planes):
        return []
    # Each half-space contributes at most one face. Construct physical plane sections
    # from intersections with the cube edges before clipping them by the other planes.
    edges = sorted(
        {
            tuple(sorted((a, b)))
            for row in face_indices
            for a, b in zip(row, np.roll(row, -1))
        }
    )
    faces = [(v[list(row)], -1) for row in face_indices]
    for k, (normal, c) in enumerate(planes):
        # A cut coincident with a cube face has one physical owner and one face.
        faces = [(face, tag) for face, tag in faces if not np.all(face @ normal == c)]
        points = []
        for i, j in edges:
            a, b = v[j], v[i]
            da, db = normal @ a - c, normal @ b - c
            if da == 0:
                points.append(a)
            if db == 0:
                points.append(b)
            if da * db < 0:
                points.append(a + da / (da - db) * (b - a))
        if points:
            points = np.unique(points, axis=0)
            if len(points) >= 3:
                unit = normal / np.linalg.norm(normal)
                tangent = np.cross(np.eye(3)[np.argmin(abs(unit))], unit)
                xy = points - points.mean(axis=0)
                idx = np.argsort(np.arctan2(xy @ np.cross(unit, tangent), xy @ tangent))
                faces.append((points[idx], k))
    result = []
    for face, tag in faces:
        for k, (normal, c) in enumerate(planes):
            if k != tag and len(face):
                face = clip(face, normal, c)
        if len(face) >= 3:
            result.append((face, tag))
    return result


def prepare(n, order, directory):
    directory.mkdir(parents=True, exist_ok=True)
    ij_list = list(product(range(n), repeat=3))
    roots = [[] for _ in range(3)]
    masters = {}

    def grain(x):
        return 0 if CUT @ x < 0.31 else 1 + int(x[2] > TRIPLE)

    hexes = []
    for ij in ij_list:
        g = grain((np.array(ij) + 0.5) / n)
        roots[g].append(ij)
        nodes = [masters.setdefault((g, *p), len(masters)) for p in ij + CORNERS]
        hexes.append((g, ij, nodes))
    if any(not r for r in roots):
        raise ValueError("every physical grain needs nominal cells")
    with (directory / "masters.msh").open("w") as f:
        f.write(f"$MeshFormat\n2.2 0 8\n$EndMeshFormat\n$Nodes\n{len(masters)}\n")
        for (g, *p), i in masters.items():
            print(i + 1, *(np.array(p) / n), file=f)
        boundary = []
        for g, ij, nodes in hexes:
            if ij[0] == 0:
                boundary.append((14, np.array(nodes)[[0, 3, 7, 4]]))
            if ij[0] == n - 1:
                boundary.append((12, np.array(nodes)[[1, 2, 6, 5]]))
        f.write(f"$EndNodes\n$Elements\n{len(hexes) + len(boundary)}\n")
        for i, (g, ij, nodes) in enumerate(hexes):
            print(i + 1, 5, 2, g + 1, g + 1, *(np.array(nodes) + 1), file=f)
        for i, (bid, nodes) in enumerate(boundary, len(hexes) + 1):
            print(i, 3, 2, bid, bid, *(nodes + 1), file=f)
        f.write("$EndElements\n")

    def extension(ij, g):
        rows = []
        for p in ij + CORNERS:
            key = (g, *p)
            if key in masters:
                rows.append({masters[key]: 1.0})
            else:
                root = min(
                    roots[g], key=lambda r: np.sum((2 * p - 2 * np.array(r) - 1) ** 2)
                )
                vals = shape((p - root)[None, :])[0][0]
                rows.append(
                    {masters[g, *v]: w for v, w in zip(root + CORNERS, vals) if w}
                )
        cols = sorted(set().union(*rows))
        return cols, np.array([[r.get(c, 0.0) for c in cols] for r in rows])

    q, w = rule(order, 3)
    sq, sw = rule(order, 2)
    x, y, z = q.T
    simplex = np.stack([x, (1 - x) * y, (1 - x) * (1 - y) * z], axis=1)
    dw = w * (1 - x) ** 2 * (1 - y)
    Z = np.array([0.0, 0.0, 1.0])
    planes = [
        [(CUT, 0.31)],
        [(-CUT, -0.31), (Z, TRIPLE)],
        [(-CUT, -0.31), (-Z, -TRIPLE)],
    ]
    parents = {tuple(ij): cell for cell, (_, ij, _) in enumerate(hexes)}
    volumes = np.zeros(3)
    areas = np.zeros(3)
    with (directory / "physical.dat").open("w") as f:
        # Each grain-cell block stores one extension per corner and physical quadrature.
        print("SCZM_PHYSICAL_V1", 3, len(masters), len(hexes), file=f)
        for g, *v in masters:
            print(g + 1, *(np.array(v) / n), file=f)
        for _, ij, _ in hexes:
            print("HEX8", *((ij + CORNERS) / n).ravel(), file=f)

        def record(g, other, ij, pts, wts, N):
            cell = parents[tuple(ij)]
            print(g + 1, other + 1, cell, cell, len(wts), *N, file=f)
            for side in [g, other] if other >= 0 else [g]:
                cols, E = extension(ij, side)
                print(len(cols), *cols, file=f)
                np.savetxt(f, E, fmt="%.17g")
            np.savetxt(f, np.column_stack((pts, wts)), fmt="%.17g")

        for ij in ij_list:
            ij = np.array(ij)
            for g, halfspaces in enumerate(planes):
                faces = polytope(ij, n, halfspaces)
                if not faces:
                    continue
                center = np.vstack([p for p, _ in faces]).mean(axis=0)
                pts = []
                weights = []
                for face, tag in faces:
                    for a, b in zip(face[1:-1], face[2:]):
                        edge = np.array([face[0], a, b]) - center
                        jac = abs(np.linalg.det(edge))
                        if jac:
                            pts.append(center + simplex @ edge)
                            weights.append(dw * jac)
                if not pts:
                    continue
                wg = np.concatenate(weights)
                volumes[g] += wg.sum()
                record(g, -1, ij, np.vstack(pts), wg, (0, 0, 0))
                # Right-hand grains own the two oblique contacts. The upper-right
                # grain also owns the horizontal contact. Orient normals minus to plus.
                if g:
                    for face, tag in faces:
                        if tag == 0 or (tag == 1 and g == 2):
                            gm = 0 if tag == 0 else 1
                            normal = CUT / np.linalg.norm(CUT) if tag == 0 else Z
                            p, wt = polygon_rule(face, sq, sw)
                            if wt and np.concatenate(wt).sum() > 0:
                                wt = np.concatenate(wt)
                                areas[g - 1 if tag == 0 else 2] += wt.sum()
                                record(gm, g, ij, np.vstack(p), wt, normal)
        print("END", file=f)
    left = 0.31 + 0.12 + 0.09
    lower = TRIPLE * (1 - 0.31 - 0.12 - 0.09 * TRIPLE)
    np.testing.assert_allclose(
        volumes, [left, lower, 1 - left - lower], atol=3e-14, rtol=0
    )
    np.testing.assert_allclose(
        areas,
        [
            TRIPLE * np.linalg.norm(CUT),
            (1 - TRIPLE) * np.linalg.norm(CUT),
            1 - 0.31 - 0.12 - 0.18 * TRIPLE,
        ],
        atol=3e-14,
        rtol=0,
    )
    print(n, len(masters), volumes, areas)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("output", type=Path)
    p.add_argument("--n", type=int, default=2)
    p.add_argument("--order", type=int, default=3)
    a = p.parse_args()
    prepare(a.n, a.order, a.output)
