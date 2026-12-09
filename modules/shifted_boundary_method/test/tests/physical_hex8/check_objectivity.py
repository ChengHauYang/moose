"""Superpose a rigid rotation on the loaded three-grain crystal problem and check every master."""

import argparse
from pathlib import Path

import numpy as np
from check_operator import geometry, read_solution


def rotation():
    axis = np.array([1.0, 2.0, 3.0]) / np.sqrt(14.0)
    skew = np.cross(axis, np.eye(3)).T
    angle = np.deg2rad(37.0)
    return np.eye(3) + np.sin(angle) * skew + (1 - np.cos(angle)) * (skew @ skew)


def write_input(path):
    Q = rotation()
    coeff = Q - np.eye(3)
    load = Q @ np.array([0.09, 0.03, -0.02])
    with path.open("w") as f:
        print("!include crystal.i", file=f)
        for i, comp in enumerate("xyz"):
            name = ("pull", "shear_y", "shear_z")[i]
            rigid = "+".join(f"({c:.17g})*{v}" for v, c in zip("xyz", coeff[i]))
            # At x=0 and x=1 this prescribes Q(X+d(t))-X at the two supports.
            print(
                f"[Functions/{name}]\n expression := '{rigid}+({load[i]:.17g})*x*t'\n[]",
                file=f,
            )
            print(
                f"[ICs/rot_{comp}]\n type = FunctionIC\n variable = u{comp}\n function = {name}\n[]",
                file=f,
            )
            print(f"[BCs/l{comp}]\n function := {name}\n[]", file=f)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument(
        "--reference", type=Path, help="Unrotated, two-increment crystal run"
    )
    args = p.parse_args()
    if args.reference is None:
        write_input(args.directory / "rotated.i")
        return
    dim, m, _ = geometry(args.directory / "physical.dat")
    coord = m[:, 1:]
    Q = rotation()
    for step in (1, 2):
        u = read_solution(args.reference / "crystal_out.e", dim, m, step)
        actual = read_solution(args.directory / "rotated_out.e", dim, m, step)
        pulled = (coord + actual) @ Q - coord
        # Normalize by the physical deformation after removing the prescribed rigid motion.
        err = np.linalg.norm(pulled - u) / np.linalg.norm(u)
        print(
            f"step {step}: relative master displacement difference after undoing 37 deg rotation {err:.3e}"
        )
        assert err < 1e-8


if __name__ == "__main__":
    main()
