"""Check polynomial reproduction and grainwise traces on cut Cartesian Q1 patches."""

from itertools import product
import numpy as np


def check(dim, n=4):
    bits = np.array(list(product((0, 1), repeat=dim)))
    cells = list(product(range(n), repeat=dim))
    junction = 0.53

    def wall(x):
        return (
            0.41 + 0.19 * x[..., 1]
            if dim == 2
            else 0.31 + 0.24 * x[..., 1] + 0.18 * x[..., 2]
        )

    def tag(x):
        return 0 if x[0] < wall(x) else 1 + int(x[-1] > junction)

    def intersects(ij, g):
        lo = np.array(ij, dtype=float) / n
        hi = lo + 1 / n
        if g == 1:
            hi[-1] = min(hi[-1], junction)
        if g == 2:
            lo[-1] = max(lo[-1], junction)
        if (lo >= hi).any():
            return False
        return lo[0] < wall(hi) if g == 0 else hi[0] > wall(lo)

    roots = [[] for _ in range(3)]
    masters = {}
    for ij in cells:
        g = tag((np.array(ij) + 0.5) / n)
        roots[g].append(ij)
        for p in bits + ij:
            masters.setdefault((g, *p), len(masters))
    p0 = np.array(list(masters))[:, 1:] / n
    rng = np.random.default_rng(5319)
    random_values = rng.normal(size=(len(masters), dim))
    # All square-free monomials form a basis for Cartesian Q1, including xyz.
    modes = np.stack([np.prod(np.where(b, p0, 1), axis=1) for b in bits], axis=1)
    data = np.column_stack((modes, random_values))

    def local_values(ref):
        return np.prod(np.where(bits, ref, 1 - ref), axis=1)

    def extend(g, p):
        key = (g, *p)
        if key in masters:
            return data[masters[key]]
        root = min(roots[g], key=lambda r: np.sum((2 * p - 2 * np.array(r) - 1) ** 2))
        ids = [masters[(g, *v)] for v in bits + root]
        return local_values(p - root) @ data[ids]

    active = {
        (g, *ij): np.array([extend(g, v) for v in bits + ij])
        for g in range(3)
        for ij in cells
        if intersects(ij, g)
    }
    traces = 0
    for (g, *ij), values in active.items():
        x = rng.uniform(size=dim)
        physical = (ij + x) / n
        expected = np.prod(np.where(bits, physical, 1), axis=1)
        np.testing.assert_allclose(
            (local_values(x) @ values)[: len(bits)], expected, atol=5e-15, rtol=0
        )
        for axis in range(dim):
            neighbor = np.array(ij)
            neighbor[axis] += 1
            if (g, *neighbor) not in active:
                continue
            x = rng.uniform(size=dim)
            x[axis] = 1
            left = local_values(x) @ values
            x[axis] = 0
            right = local_values(x) @ active[(g, *neighbor)]
            np.testing.assert_allclose(left, right, atol=5e-15, rtol=0)
            traces += 1
    print(
        f"{dim}D: {len(masters)} grainwise controls, {len(active)} active grain-cell pairs, {traces} shared faces"
    )


if __name__ == "__main__":
    check(2)
    check(3)
