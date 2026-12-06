#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
baseline=6d70fb53d21c110e77bfe788bfa14f5213ea64d7
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
for name in src/dsp/vocoder.c src/dsp/vocoder.h tools/m1_test.c; do
    git show "$baseline:$name" > "$scratch/${name##*/}"
done
"${CC:-cc}" -std=c11 -O2 -ffp-contract=off -I"$scratch" \
    "$scratch/m1_test.c" "$scratch/vocoder.c" -lm -o "$scratch/baseline"
"${CC:-cc}" -std=c11 -O2 -ffp-contract=off -Isrc/dsp \
    tools/m1_test.c src/dsp/vocoder.c -lm -o "$scratch/current"
for rate in 32000 44100 48000 96000; do
    "$scratch/baseline" "$rate" > "$scratch/baseline.f32"
    "$scratch/current" "$rate" > "$scratch/current.f32"
    cmp "$scratch/baseline.f32" "$scratch/current.f32"
done
echo "Classic M1 automation matched byte for byte at all four rates"
