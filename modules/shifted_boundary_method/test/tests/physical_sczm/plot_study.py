"""Plot physical errors against the common fitted reference at each refinement."""

import argparse
import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.backends.backend_pdf import PdfPages
from matplotlib.lines import Line2D
from matplotlib.ticker import FuncFormatter
import numpy as np


def main(study):
    with (study / "errors.csv").open() as f:
        rows = list(csv.DictReader(f))
    with (study / "equilibrium.csv").open() as f:
        solves = list(csv.DictReader(f))
    # Use nested symbols so coincident implementations are visible at the true h.
    styles = {
        "kokkos": ("o", "#008780", 8, "-"),
        "cpu": ("+", "#244968", 7, "-"),
        "python": (".", "#203447", 3, "-"),
        "fitted": ("D", "#b45120", 4, "--"),
    }
    names = {
        "kokkos": "MOOSE Kokkos · OpenMP",
        "cpu": "MOOSE CPU",
        "python": "Python Cartesian",
        "fitted": "Python fitted Q1",
    }
    titles = {"u": "Displacement", "opening": "Opening", "traction": "Nominal traction"}
    plt.rcParams.update(
        {
            "font.size": 9,
            "axes.spines.top": False,
            "axes.spines.right": False,
            "pdf.fonttype": 42,
        }
    )
    with PdfPages(study / "convergence.pdf") as book:
        for case in range(1, 9):
            selected = [r for r in rows if int(r["case"]) == case]
            nr = int(selected[0]["reference_n"])
            multi = case > 4
            fig = plt.figure(figsize=(12, 8.1 if multi else 4.5))
            if multi:
                gs = fig.add_gridspec(
                    3,
                    4,
                    left=0.085,
                    right=0.98,
                    top=0.81,
                    bottom=0.09,
                    hspace=0.95,
                    wspace=0.65,
                )
                panels = [("u", "body", gs[0, 0:2])]
                panels += [
                    (q, d, gs[i, j])
                    for i, q in enumerate(("opening", "traction"), 1)
                    for j, d in enumerate(("all", "01", "02", "12"))
                ]
            else:
                gs = fig.add_gridspec(
                    1, 3, left=0.085, right=0.98, top=0.70, bottom=0.18, wspace=0.45
                )
                panels = [
                    ("u", "body", gs[0, 0]),
                    ("opening", "all", gs[0, 1]),
                    ("traction", "all", gs[0, 2]),
                ]
            for quantity, domain, slot in panels:
                ax = fig.add_subplot(slot)
                rates = {}
                for method, (marker, color, size, ls) in styles.items():
                    subset = sorted(
                        (
                            r
                            for r in selected
                            if (r["quantity"], r["domain"], r["method"])
                            == (quantity, domain, method)
                        ),
                        key=lambda r: int(r["n"]),
                    )
                    n = np.array([int(r["n"]) for r in subset])
                    y = np.array([float(r["relative_L2"]) for r in subset])
                    h = 1 / n
                    ax.loglog(
                        h,
                        y,
                        ls=ls,
                        marker=marker,
                        ms=size,
                        color=color,
                        lw=1,
                        markerfacecolor=(
                            "white" if method in ("kokkos", "fitted") else color
                        ),
                    )
                    rates[method] = np.log(y[-2] / y[-1]) / np.log(h[-2] / h[-1])
                region = (
                    r"\Omega"
                    if domain == "body"
                    else (r"\Gamma" if domain == "all" else r"\Gamma_{" + domain + "}")
                )
                vh, vr = (
                    (r"[u_h]", r"[u_r]")
                    if quantity == "opening"
                    else (
                        (r"t_{0,h}", r"t_{0,r}")
                        if quantity == "traction"
                        else ("u_h", "u_r")
                    )
                )
                ax.set_ylabel(
                    r"$\frac{\|"
                    + vh
                    + "-"
                    + vr
                    + r"\|_{L^2("
                    + region
                    + r")}}{\|"
                    + vr
                    + r"\|_{L^2("
                    + region
                    + r")}}$",
                    fontsize=12,
                )
                ax.set_title(
                    titles[quantity] + r"  $" + region + "$",
                    loc="left",
                    fontsize=10,
                    weight="bold",
                )
                ax.set_xticks(h, labels=[f"1/{i}" for i in n])
                ax.minorticks_off()
                low, high = ax.get_ylim()
                marks = [
                    m * 10.0**e
                    for e in range(
                        int(np.floor(np.log10(low))), int(np.ceil(np.log10(high))) + 1
                    )
                    for m in (1, 2, 5)
                    if low < m * 10.0**e < high
                ]
                ax.set_yticks(marks[:: max(1, int(np.ceil(len(marks) / 4)))])
                ax.yaxis.set_major_formatter(
                    FuncFormatter(lambda value, _: f"{value:.3g}")
                )
                ax.grid(True, alpha=0.24)
                ax.set_xlabel(
                    r"Mesh spacing $h=1/N$"
                    + f"\nRates   Cartesian {rates['cpu']:.2f}    Fitted {rates['fitted']:.2f}",
                    fontsize=8,
                )
            if multi:
                table_ax = fig.add_subplot(gs[0, 2:])
                table_ax.axis("off")
                selected_solves = sorted(
                    (
                        r
                        for r in solves
                        if int(r["case"]) == case and r["method"] == "cpu"
                    ),
                    key=lambda r: int(r["n"]),
                )
                table_ax.set_title(
                    "Right-edge reaction and Newton iterations · MOOSE CPU",
                    fontsize=10,
                    loc="left",
                )
                table = table_ax.table(
                    cellText=[
                        [
                            r["n"],
                            f"{float(r['right_Rx']):.6f}",
                            f"{float(r['right_Ry']):.6f}",
                            r["iterations"],
                        ]
                        for r in selected_solves
                    ],
                    colLabels=["N", "Rx", "Ry", "Iterations"],
                    cellLoc="center",
                    bbox=(0, 0, 1, 0.93),
                    edges="horizontal",
                )
                table.auto_set_font_size(False)
                table.set_fontsize(8)
                for cell in table.get_celld().values():
                    cell.set_linewidth(0.35)
            handles = [
                Line2D(
                    [],
                    [],
                    color=color,
                    ls=ls,
                    marker=marker,
                    ms=sz,
                    markerfacecolor="white" if k in ("kokkos", "fitted") else color,
                    label=names[k],
                )
                for k, (marker, color, sz, ls) in styles.items()
            ]
            fig.legend(
                handles=handles,
                ncol=4,
                loc="upper left",
                bbox_to_anchor=(0.072, 0.912 if multi else 0.87),
                frameon=False,
            )
            geom = "Three grains" if multi else "Oblique interface"
            strain = "Finite strain" if (case - 1) % 4 >= 2 else "Small strain"
            proj = "on" if case % 2 == 0 else "off"
            fig.text(
                0.075,
                0.96,
                f"Case {case}   {geom}   ·   {strain}   ·   Volumetric correction {proj}",
                fontsize=16,
                weight="bold",
            )
            fig.text(
                0.075,
                0.925 if multi else 0.902,
                f"Unit square. Reference r: body-fitted Q1, N = {nr}. Rates use N = 16 and 32. Cartesian methods share the same aggregated Q1 controls.",
                fontsize=9,
            )
            fig.savefig(
                study / f"case_{case:02}.pdf", bbox_inches="tight", pad_inches=0.18
            )
            book.savefig(fig, bbox_inches="tight", pad_inches=0.18)
            plt.close(fig)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("study", type=Path)
    main(p.parse_args().study)
