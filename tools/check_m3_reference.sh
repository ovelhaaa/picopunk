#!/usr/bin/env bash
# M2 automation and external-carrier reference through the integrated C vocoder.
set -euo pipefail
cd "$(dirname "$0")/.."
baseline=3f24f7a304ea706aa4cdf56e5497fd26d91cce30
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
for name in src/dsp/vocoder.c src/dsp/vocoder.h tools/m2_test.c; do
    git show "$baseline:$name" > "$scratch/${name##*/}"
done
"${CC:-cc}" -std=c11 -O2 -ffp-contract=off -I"$scratch" \
    "$scratch/m2_test.c" "$scratch/vocoder.c" -lm -o "$scratch/baseline"
"${CC:-cc}" -std=c11 -O2 -ffp-contract=off -Isrc/dsp \
    tools/m2_test.c src/dsp/vocoder.c -lm -o "$scratch/current"
for rate in 32000 44100 48000 96000; do
    "$scratch/baseline" "$rate" > "$scratch/baseline.f32"
    "$scratch/current" "$rate" > "$scratch/current.f32"
    cmp "$scratch/baseline.f32" "$scratch/current.f32"
done
echo "Integrated M2 automation matched byte for byte at all four rates"
