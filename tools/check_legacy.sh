#!/usr/bin/env bash
# Verify the current steady fully wet Legacy path with the original source.
set -euo pipefail
cd "$(dirname "$0")/.."
baseline=3f54e352dead2cfe8187ab25d599798ceebd4598
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
mkdir -p "$scratch/original" "$scratch/current"
for name in vocoder.c vocoder.h; do
    git show "$baseline:src/dsp/$name" > "$scratch/original/$name"
done
for version in original current; do
    source_dir="$scratch/original"
    [[ "$version" == original ]] || source_dir=src/dsp
    "${CC:-cc}" -std=c11 -O2 -ffp-contract=off -I"$source_dir" \
        tools/baseline_probe.c "$source_dir/vocoder.c" -lm -o "$scratch/$version/probe"
    (cd "$scratch/$version" && ./probe)
done
for rate in 32000 44100 48000 96000; do
    cmp "$scratch/original/legacy-$rate.f32" "$scratch/current/legacy-$rate.f32"
done
echo "Legacy fully wet reference matched byte for byte at all four rates"
