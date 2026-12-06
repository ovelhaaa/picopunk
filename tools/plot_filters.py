#!/usr/bin/env python3
"""Plot the coefficient sweep from tools/filters.c (optional matplotlib)."""
import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path)
    parser.add_argument("figure", type=Path)
    args = parser.parse_args()
    bands = [[] for _ in range(21)]
    with args.csv.open() as source:
        for row in csv.DictReader(source):
            bands[int(row["band"])].append(row)
    fig, axes = plt.subplots(3, sharex=True, figsize=(10, 8), layout="constrained")

    def line(ax, rows, column, **style):
        ax.semilogx([float(row["hz"]) for row in rows],
                    [float(row[column]) for row in rows], **style)

    for band in bands[:20]:
        line(axes[0], band, "analysis_gain", alpha=0.6)
        line(axes[1], band, "synthesis_gain", alpha=0.6)
    line(axes[0], bands[20], "analysis_gain", color="black", label="Bank RSS")
    line(axes[1], bands[20], "synthesis_gain", color="black", label="Bank RSS")
    line(axes[2], bands[20], "static_weight", label="Calibrated Static")
    line(axes[2], bands[20], "legacy_weight", label="Legacy")
    for ax, label in zip(axes, ["Analysis amplitude", "Synthesis amplitude",
                                "Controlled tone model amplitude"]):
        ax.set_ylabel(label)
        ax.grid(True, alpha=0.25)
    axes[0].legend()
    axes[1].legend()
    axes[2].legend()
    axes[2].set_xlabel("Frequency (Hz)")
    fig.savefig(args.figure, dpi=140)


if __name__ == "__main__":
    main()
