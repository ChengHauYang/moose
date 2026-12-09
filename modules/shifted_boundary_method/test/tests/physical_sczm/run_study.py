"""Run physical-quadrature MOOSE solves with a separate directory for each case."""

import argparse
from itertools import product
from pathlib import Path
import subprocess
import sys

from prepare_case import prepare


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--levels", nargs="+", type=int, default=[4, 8, 16, 32])
    parser.add_argument(
        "--backends",
        nargs="+",
        choices=["cpu", "kokkos", "cuda"],
        default=["cpu", "kokkos"],
    )
    args = parser.parse_args()
    exe = args.executable.resolve(strict=True)
    failed = []
    for n in args.levels:
        if n < 4 or n % 2:
            parser.error("benchmark resolutions must be even and at least four")
        for case, (multiple, finite, project) in enumerate(
            product((False, True), repeat=3), 1
        ):
            for backend in args.backends:
                path = args.output / backend / f"n{n}" / f"case{case}"
                prepare(path, n, multiple, finite, project, backend != "cpu")
                command = [str(exe), "-i", "case.i"]
                command.append(
                    "--compute-device=cuda"
                    if backend == "cuda"
                    else "--compute-device=cpu"
                )
                with (path / "solve.log").open("w") as log:
                    p = subprocess.run(
                        command, cwd=path, stdout=log, stderr=subprocess.STDOUT
                    )
                if (
                    p.returncode
                    or "Solve Converged!" not in (path / "solve.log").read_text()
                ):
                    failed.append(str(path))
                print(f"{n=} {case=} {backend=} exit={p.returncode}", flush=True)
    if failed:
        sys.exit("Failed solves: " + ", ".join(failed))


if __name__ == "__main__":
    main()
