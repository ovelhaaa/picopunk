#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
make PROFILE=optimized all
directory="${1:-build/m2}"
mkdir -p "$directory"
for rate in 32000 44100 48000 96000; do
    build/optimized/m2_measure filters "$rate" > "$directory/filters-$rate.csv"
    build/optimized/m2_measure shelf "$rate" > "$directory/shelf-$rate.csv"
done
build/optimized/m2_measure benchmark > "$directory/benchmark.csv"
python3 tools/m2_lab.py "$directory"
