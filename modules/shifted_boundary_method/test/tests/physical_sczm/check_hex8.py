"""Compare HEX8 virtual work on a cut cube by tensor and fitted simplex quadrature."""

import argparse
from itertools import permutations, product

import numpy as np
from numpy.polynomial.legendre import leggauss


CORNERS = np.array(list(product((0, 1), repeat=3)))
INDEX = {tuple(a): i for i, a in enumerate(CORNERS)}
JUNCTION = 0.53


def wall(y, z):
    return 0.31 + 0.24 * y + 0.18 * z


def basis(p):
    factors = np.where(CORNERS, p[:, None, :], 1 - p[:, None, :])
    grad = np.stack(
        [
            (2 * CORNERS[:, i] - 1) * np.prod(np.delete(factors, i, axis=2), axis=2)
            for i in range(3)
        ],
        axis=2,
    )
    return factors.prod(axis=2), grad


def rule(n, dim):
    x, w = leggauss(n)
    idx = np.array(list(product(range(n), repeat=dim)))
    return (1 + x[idx]) / 2, np.prod(w[idx] / 2, axis=1)


def bulk_rule(side, low, high, tet, n):
    """Two integrations of one six-faced polyhedron bounded by planar faces."""
    vertices = CORNERS.astype(float)
    vertices[:, 2] = low + (high - low) * vertices[:, 2]
    cut = wall(vertices[:, 1], vertices[:, 2])
    vertices[:, 0] = np.where(CORNERS[:, 0], 1 if side else cut, cut if side else 0)
    q, w = rule(n, 3)
    if not tet:
        values, grads = basis(q)
        return values @ vertices, w * np.linalg.det(
            np.einsum("ai,naj->nij", vertices, grads)
        )
    # Six tetrahedra around the common body diagonal. Duffy integration of each.
    x, y, z = q.T
    simplex = np.column_stack((x, (1 - x) * y, (1 - x) * (1 - y) * z))
    weights = w * (1 - x) ** 2 * (1 - y)
    pts, wgts = [], []
    for perm in permutations(range(3)):
        path = np.vstack(
            (
                np.zeros(3, dtype=int),
                np.cumsum(np.eye(3, dtype=int)[list(perm)], axis=0),
            )
        )
        v = vertices[[INDEX[tuple(i)] for i in path]]
        edge = v[1:] - v[0]
        pts.append(v[0] + simplex @ edge)
        wgts.append(weights * abs(np.linalg.det(edge)))
    return np.vstack(pts), np.concatenate(wgts)


def surface_rule(face, triangles, n):
    q, w = rule(n, 2)
    a, b = q.T

    def map_face(a, b):
        if face < 2:
            lo, hi = (0, JUNCTION) if face == 0 else (JUNCTION, 1)
            z = lo + (hi - lo) * b
            return np.column_stack((wall(a, z), a, z))
        cut = wall(a, JUNCTION)
        return np.column_stack((cut + (1 - cut) * b, a, np.full(a.shape, JUNCTION)))

    normal = np.array([1.0, -0.24, -0.18]) if face < 2 else np.array([0.0, 0.0, 1.0])
    normal /= np.linalg.norm(normal)
    if triangles:
        verts = map_face(np.array([0.0, 1.0, 1.0, 0.0]), np.array([0.0, 0.0, 1.0, 1.0]))
        pts, wgts = [], []
        for ids in ([0, 1, 2], [0, 2, 3]):
            v, e, f = verts[ids]
            pts.append(v + a[:, None] * (e - v) + ((1 - a) * b)[:, None] * (f - v))
            wgts.append(w * (1 - a) * np.linalg.norm(np.cross(e - v, f - v)))
        return np.vstack(pts), np.concatenate(wgts), normal
    area = (
        (JUNCTION if face == 0 else 1 - JUNCTION) / normal[0]
        if face < 2
        else 1 - wall(a, JUNCTION)
    )
    return map_face(a, b), w * area, normal


def assemble(u, finite, projected, tet, n, nu):
    residual = np.zeros_like(u)
    volumes = np.zeros(3)
    areas = []
    centroid_error = 0.0
    for g, (right, lo, hi) in enumerate(
        [(False, 0.0, 1.0), (True, 0.0, JUNCTION), (True, JUNCTION, 1.0)]
    ):
        x, w = bulk_rule(right, lo, hi, tet, n)
        if tet and g == 0:
            # Match the junction segmentation across the oblique face. Both left
            # pieces belong to one grain-cell and therefore share a single F-bar.
            lower = bulk_rule(False, 0.0, JUNCTION, True, n)
            upper = bulk_rule(False, JUNCTION, 1.0, True, n)
            x, w = (np.concatenate(values) for values in zip(lower, upper))
        _, grad = basis(x)
        h = np.einsum("ai,naj->nij", u[g], grad)
        mean = lambda v: np.einsum("n,nij->ij", w, v) / w.sum()
        centroid = np.average(x, axis=0, weights=w)
        centroid_error = max(
            centroid_error, np.max(np.abs(mean(grad) - basis(centroid[None, :])[1][0]))
        )
        mu = (1.0, 1.65, 0.78)[g]
        lam = 2 * mu * nu / (1 - 2 * nu)
        I = np.eye(3)
        if finite:
            F = I + h
            J = np.linalg.det(F)
            invT = np.linalg.inv(F).transpose(0, 2, 1)
            if projected:
                M = mean(F)
                jm = np.linalg.det(M)
                alpha2 = (jm / J) ** (2 / 3)
                q = mu * alpha2 * np.einsum("nij,nij->n", F, F) / 3
                # Pull back the variation of det(<F>), shared by the entire grain-cell.
                P = (mu * alpha2)[:, None, None] * F - q[:, None, None] * invT
                P += (np.average(q, weights=w) + lam * np.log(jm) - mu) * np.linalg.inv(
                    M
                ).T
            else:
                P = mu * F + (lam * np.log(J) - mu)[:, None, None] * invT
        else:
            d = np.trace(h, axis1=1, axis2=2)
            pressure = (
                (lam + 2 * mu / 3) * np.average(d, weights=w) - 2 * mu * d / 3
                if projected
                else lam * d
            )
            P = mu * (h + h.transpose(0, 2, 1)) + pressure[:, None, None] * I
        residual[g] += np.einsum("n,nij,naj->ai", w, P, grad)
        volumes[g] = w.sum()
    for face, (gm, gp) in enumerate([(0, 1), (0, 2), (1, 2)]):
        x, w, N = surface_rule(face, tet, n)
        val, grad = basis(x)
        traction = 12 * (val @ (u[gp] - u[gm]))
        if finite:
            Fm = np.eye(3) + np.einsum("ai,naj->nij", (u[gm] + u[gp]) / 2, grad)
            area_vector = np.linalg.det(Fm)[:, None] * (
                np.linalg.inv(Fm).transpose(0, 2, 1) @ N
            )
            # Algebraic dot product preserves the complex-step derivative of Nanson's area.
            traction *= np.sqrt((area_vector**2).sum(axis=1))[:, None]
        force = np.einsum("n,na,ni->ai", w, val, traction)
        residual[gp] += force
        residual[gm] -= force
        areas.append(w.sum())
    return residual, volumes, areas, centroid_error


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--nu", type=float, default=0.45)
    nu = parser.parse_args().nu
    if not -1 < nu < 0.5:
        parser.error("Poisson ratio must lie strictly between -1 and 1/2")
    # Every TET10 edge trace is quadratic. HEX8 xyz is cubic on a body diagonal.
    t = 0.25
    q = (1.5 * t - 0.5) * t
    assert t**3 - q == 3 / 64
    print(f"nu={nu}; HEX8 xyz minus its TET10 edge interpolant at t=1/4: {t**3 - q:g}")
    rng = np.random.default_rng(748)
    u = rng.normal(size=(3, 8, 3)) * 0.025
    v = rng.normal(size=u.shape)
    # Complex step has no subtractive cancellation on this positive-determinant branch.
    step = 1e-24
    for finite, projected in product((False, True), repeat=2):
        results = [
            assemble(u + 1j * step * v, finite, projected, tet, 6, nu)
            for tet in (False, True)
        ]
        a, b = (r[0] for r in results)
        diffs = [
            np.linalg.norm(x - y) / np.linalg.norm(x)
            for x, y in ((a.real, b.real), (a.imag, b.imag))
        ]
        for r in results:
            cutmean = wall(0.5, 0.5)
            lower = JUNCTION * (1 - wall(0.5, JUNCTION / 2))
            np.testing.assert_allclose(
                r[1], [cutmean, lower, 1 - cutmean - lower], rtol=2e-14
            )
            length = np.linalg.norm([1, 0.24, 0.18])
            np.testing.assert_allclose(
                r[2],
                [length * JUNCTION, length * (1 - JUNCTION), 1 - wall(0.5, JUNCTION)],
                rtol=2e-14,
            )
            # Normalize the force balance by the magnitude of the assembled forces.
            force = r[0].real
            assert (
                np.linalg.norm(force.sum(axis=(0, 1)))
                < 50 * np.finfo(float).eps * np.abs(force).sum()
            )
        # Integrands are polynomial for small strain. For finite strain the tolerance
        # includes quadrature error; check the fitted integral again at higher order.
        if finite:
            high = assemble(u + 1j * step * v, finite, projected, True, 8, nu)[0]
            for x, y in ((high.real, b.real), (high.imag, b.imag)):
                assert np.linalg.norm(x - y) / np.linalg.norm(x) < 1e-9
        assert max(diffs) < (2e-9 if finite else 5e-13), diffs
        print(
            f"finite={finite} projected={projected} relative R={diffs[0]:.3e} dR[v]={diffs[1]:.3e}"
        )
    print(
        f"max absolute mean shape-gradient error using the centroid alone: {results[0][3]:.6g}"
    )


if __name__ == "__main__":
    main()
