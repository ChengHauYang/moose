"""Write Cartesian root cells and matching physical TRI6 integration patches (Gmsh 2)."""

import argparse
from fractions import Fraction
from itertools import product
from pathlib import Path

F = Fraction
YJ = F(53, 100)


def wall(y):
    """Position of the oblique material interface on a horizontal line."""
    return F(41, 100) + F(19, 100) * y


def clip(vertices, distance):
    """Retain a positive half-plane, using rational intersections at junctions."""
    result = []
    if vertices:
        last = vertices[-1]
        previous = distance(*last)
        for end in vertices:
            current = distance(*end)
            if previous * current < 0:
                ratio = previous / (previous - current)
                result.append(tuple(a + ratio * (b - a) for a, b in zip(last, end)))
            if current >= 0:
                result.append(end)
            previous, last = current, end
    return result


class Gmsh:
    """Use common physical vertices and midpoint nodes across matching patches."""

    def __init__(self):
        self.nodes = {}
        self.elements = []

    def add(self, kind, tag, points):
        ids = [self.nodes.setdefault(p, len(self.nodes) + 1) for p in points]
        self.elements.append((kind, tag, ids))

    def write(self, path):
        with path.open("w") as f:
            f.write(
                f"$MeshFormat\n2.2 0 8\n$EndMeshFormat\n$Nodes\n{len(self.nodes)}\n"
            )
            for (x, y), idx in self.nodes.items():
                f.write(f"{idx} {float(x):.17g} {float(y):.17g} 0\n")
            f.write(f"$EndNodes\n$Elements\n{len(self.elements)}\n")
            for idx, (kind, tag, ids) in enumerate(self.elements, 1):
                print(idx, kind, 2, tag, tag, *ids, file=f)
            f.write("$EndElements\n")


def make_meshes(n, multiple, path):
    """Create a face-matching integration triangulation and assign nominal cell grains."""
    background = Gmsh()
    physical = Gmsh()
    for i, j in product(range(n), repeat=2):
        x, y = F(i, n), F(j, n)
        h = F(1, n)
        square = [(x, y), (x + h, y), (x + h, y + h), (x, y + h)]
        cx, cy = x + h / 2, y + h / 2
        grain = 1 if cx < wall(cy) else (3 if multiple and cy > YJ else 2)
        background.add(3, grain, square)
        for side, bid in enumerate((11, 12, 13, 14)):
            if (j == 0, i == n - 1, j == n - 1, i == 0)[side]:
                background.add(1, bid, [square[side], square[(side + 1) % 4]])
        strips = (
            [clip(square, lambda x, y: YJ - y), clip(square, lambda x, y: y - YJ)]
            if multiple
            else [square]
        )
        for upper, strip in enumerate(strips):
            for right in (False, True):
                tag = 2 + upper if right else 1
                poly = clip(strip, lambda x, y: (x - wall(y)) * (1 if right else -1))
                for a, b in zip(poly[1:-1], poly[2:]):
                    corners = [poly[0], a, b]
                    (x0, y0), (x1, y1), (x2, y2) = corners
                    if (x1 - x0) * (y2 - y0) == (x2 - x0) * (y1 - y0):
                        continue
                    mids = [
                        tuple((x + y) / 2 for x, y in zip(p, q))
                        for p, q in zip(corners, corners[1:] + corners[:1])
                    ]
                    physical.add(9, tag, corners + mids)
    if not path.is_dir():
        path.mkdir(parents=True)
    background.write(path / "roots.msh")
    physical.write(path / "physical.msh")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--n", type=int, default=4)
    parser.add_argument("--multiple", action="store_true")
    options = parser.parse_args()
    if options.n < 2:
        parser.error("provide at least two cells per side")
    make_meshes(options.n, options.multiple, options.output)
