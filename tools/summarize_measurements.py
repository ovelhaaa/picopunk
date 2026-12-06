#!/usr/bin/env python3
"""Summarize the filter, envelope, and listening measurements for the M1 report."""
import csv
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "build/measurements"
REPORT = ROOT / "docs/measurements"
EDGES = (90, 113, 143, 180, 226, 285, 358, 451, 568, 715, 900,
         1133, 1426, 1796, 2261, 2846, 3583, 4511, 5680, 7150, 9000)


def read_rows(name):
    with (DATA / name).open() as stream:
        return list(csv.DictReader(stream))


def write_rows(name, rows):
    with (REPORT / name).open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def filter_centers(rate):
    bands = [[] for _ in range(len(EDGES))]
    for row in read_rows(f"filters-{rate}.csv"):
        bands[int(row["band"])].append({key: float(value) for key, value in row.items() if value})
    measurements = []
    for k, (low, high) in enumerate(zip(EDGES, EDGES[1:])):
        center = math.sqrt(low * high)
        nearest = min(bands[k], key=lambda row: abs(row["hz"] - center))
        combined = min(bands[-1], key=lambda row: abs(row["hz"] - center))
        passband = [row["hz"] for row in bands[k] if row["synthesis_gain"] >= math.sqrt(0.5)]
        measurements.append({
            "band": k, "center_hz": round(center, 3),
            "gain": round(nearest["synthesis_gain"], 6),
            "bandwidth_hz": round(max(passband) - min(passband), 3),
            "group_ms": nearest["synthesis_group_ms"],
            "analysis_group_ms": nearest["analysis_group_ms"],
            "weight_static": nearest["static_weight"],
            "weight_legacy": nearest["legacy_weight"],
            "synthesis_rss": combined["synthesis_gain"],
            "controlled_A": combined["static_weight"], "controlled_L": combined["legacy_weight"],
        })
    write_rows(f"filter-centers-{rate}.csv", measurements)


def envelope_summary():
    data = read_rows("envelopes.csv")
    summary = []
    for detector in ("Rectified", "RMS"):
        for band in (0, 9, 19):
            for scenario in range(4):
                group = [(float(row["time_ms"]), float(row["envelope"]), float(row["synthesis_gain"]))
                         for row in data if row["detector"] == detector and
                         int(row["band"]) == band and int(row["scenario"]) == scenario]
                time_at_peak, peak, _ = max(group, key=lambda item: item[1])
                stats = {"detector": detector, "band": band, "scenario": scenario,
                         "mean": "", "ripple_percent": "", "attack_ms": "", "decay_ms": "",
                         "gain_attack_ms": "", "peak": peak, "time_to_peak_ms": time_at_peak-50}
                if scenario in (0, 3):
                    steady = [env for time, env, _ in group if 300 <= time < 350]
                    gains = [gain for time, _, gain in group if 300 <= time < 350]
                    mean, mean_gain = sum(steady)/len(steady), sum(gains)/len(gains)

                    def cross(column, target, upward):
                        return next(row[0] for row in group if
                                    (row[0] >= 50 and row[column] >= target if upward
                                     else row[0] >= 350 and row[column] <= target))

                    stats.update(mean=mean, ripple_percent=100*(max(steady)-min(steady))/mean,
                                 attack_ms=cross(1, mean*0.9, True)-cross(1, mean*0.1, True),
                                 decay_ms=cross(1, mean*0.1, False)-cross(1, mean*0.9, False),
                                 gain_attack_ms=cross(2, mean_gain*0.9, True)-cross(2, mean_gain*0.1, True))
                summary.append(stats)
    write_rows("envelopes.csv", summary)


def gain_summary(directory):
    data = json.loads((DATA / directory / "comparison.json").read_text())
    rows = [{"fixture": fixture, "engine": engine, **report["output"]}
            for fixture, engines in data.items() for engine, report in engines.items()]
    write_rows(f"gain-{directory}.csv", rows)


if __name__ == "__main__":
    REPORT.mkdir(exist_ok=True)
    for sample_rate in (32000, 44100, 48000, 96000):
        filter_centers(sample_rate)
    envelope_summary()
    for mode in ("listening", "banded"):
        gain_summary(mode)
