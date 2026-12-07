#!/usr/bin/env python3
"""Render portable carrier events through the native synth and optional vocoder."""
import argparse
from array import array
import json
import math
from pathlib import Path
import subprocess
import sys

from lab import (ENGINES, ROOT, VOICINGS, metrics, native_program, preset_parameters,
                 preset_settings, read_wav, render_samples, write_wav)

EVENTS = {name: index for index, name in enumerate((
    "on", "off", "pedal", "bend", "notes_off", "sound_off", "panic", "parameter",
    "preset", "mode", "chord", "inversion", "scale", "key", "capture", "interval"
))}
PARAMETERS = {name: index for index, name in enumerate((
    "wave_1", "level_1", "octave_1", "semitone_1", "fine_1", "width_1",
    "wave_2", "level_2", "octave_2", "semitone_2", "fine_2", "width_2",
    "attack", "decay", "sustain", "release", "velocity", "bend_range", "detune",
    "brightness", "noise_mix", "polyphony", "unison", "phase", "gain", "noise_tone", "gain_mode"
))}
RATES = (32000, 44100, 48000, 96000)
CATALOG = ROOT / "web/carrier-presets.json"


def program(build, name):
    return native_program(build.resolve() / name)


def synth_events(events, rate, frames):
    if not isinstance(events, list):
        raise ValueError("Events must be an array.")
    result = []
    for item in events:
        if not isinstance(item, dict) or item.keys() - {"sample", "seconds", "type", "key", "channel", "value"}:
            raise ValueError(f"Invalid event {item!r}")
        if ("sample" in item) == ("seconds" in item):
            raise ValueError("Specify either sample or seconds per event.")
        timestamp = item.get("sample", item.get("seconds"))
        if type(timestamp) not in (float, int) or not math.isfinite(timestamp) or timestamp < 0:
            raise ValueError("Invalid event timestamp.")
        frame = timestamp if "sample" in item else round(rate * timestamp)
        kind = item.get("type")
        if type(frame) is not int or not 0 <= frame < frames or kind not in EVENTS:
            raise ValueError(f"Invalid event sample or type {item!r}")
        channel, key, value = item.get("channel", 0), item.get("key", 0), item.get("value", 0)
        if kind == "parameter" and isinstance(key, str):
            key = PARAMETERS.get(key, -1)
        if (type(channel) is not int or not 0 <= channel <= 17 or type(key) is not int or
                not -1 <= key <= 127 or type(value) not in (int, float) or
                not math.isfinite(value) or not -5000 <= value <= 5000):
            raise ValueError(f"Invalid event data {item!r}")
        result.append(dict(sample=frame, type=kind, channel=channel, key=key, value=value))
    return sorted(result, key=lambda e: e["sample"])


def synthesize(build, rate, frames, patch, seed, events):
    presets = json.loads(CATALOG.read_text(encoding="utf-8"))["presets"]
    index = next((i for i, p in enumerate(presets) if p["id"] == patch), None)
    if index is None:
        raise ValueError(f"Unknown carrier preset {patch!r}")
    normalized = synth_events(events, rate, frames)
    csv = "".join(f"{e['sample']},{EVENTS[e['type']]},{e['channel']},{e['key']},{e['value']}\n" for e in normalized)
    cmd = [str(program(build, "m3_synth")), str(rate), str(frames), str(index), str(seed)]
    result = subprocess.run(cmd, input=csv.encode("ascii"), capture_output=True)
    if result.returncode:
        raise ValueError(result.stderr.decode().strip())
    samples = array("f")
    samples.frombytes(result.stdout)
    if len(samples) != frames or not all(map(math.isfinite, samples)):
        raise ValueError("Invalid carrier renderer output.")
    return samples, normalized


def render_synth(args):
    frames = round(args.duration * args.rate)
    events = json.loads(args.events.read_text(encoding="utf-8"))
    samples, used = synthesize(args.build, args.rate, frames, args.synth_preset, args.seed, events)
    report = dict(carrier=metrics(samples), sample_rate=args.rate, frames=frames,
                  carrier_preset=args.synth_preset, seed=args.seed)
    if args.modulator:
        rate, m = read_wav(args.modulator)
        if rate != args.rate:
            raise ValueError("Modulator and carrier rates differ.")
        config = preset_settings(args.vocoder_preset or "m1-reference")
        layout = args.voicing or tuple(VOICINGS)[int(config["voice-layout"])]
        times = tuple(config[name] for name in ("slider-attack", "slider-rel-low", "slider-rel-high"))
        report.update(render_samples(program(args.build, "render"), rate, m, samples, args.output,
                                     tuple(ENGINES)[int(config["engine"])], args.seed, preset_parameters(config),
                                     times, layout, args.trace))
        report["vocoder_preset"] = args.vocoder_preset or "m1-reference"
    else:
        write_wav(args.output, args.rate, samples)
    if args.carrier_out:
        write_wav(args.carrier_out, args.rate, samples)
    if args.events_out:
        args.events_out.write_text(json.dumps(used, indent=2) + "\n", encoding="utf-8")
    return report


def event(seconds, kind, key=0, value=0, channel=0):
    return dict(seconds=seconds, type=kind, channel=channel, key=key, value=value)


def chord(notes, start=0, stop=1.5):
    return [event(start, "on", n, 100) for n in notes] + [event(stop, "off", n) for n in notes]


def fixtures():
    return {
        "sustained": chord([45]),
        "melody": sum((chord([n], i*.25, i*.25+.19) for i,n in enumerate([48,52,55,60,57,55,52])), []),
        "triad": chord([48,52,55]),
        "seventh": chord([48,52,55,59]),
        "six": chord([36,48,52,55,59,64]),
        "eight": chord([36,43,48,52,55,59,64,67]),
        "progression": sum((chord(notes,i*.45,i*.45+.41) for i,notes in enumerate(
            ([48,52,55,59],[45,48,52,55],[41,45,48,52],[43,47,50,53]))), []),
        "repeated": [event(0,"on",48,90),event(.12,"on",48,127),event(.25,"off",48),event(.6,"off",48)],
        "pedal-steal": [event(0,"parameter","polyphony",4),event(.01,"pedal",value=1)] +
            chord([36,43,48,52],.02,.45) + chord([55,59,62,67],.65,1.3) + [event(1.5,"pedal")],
        "automation": [event(0,"parameter",k,v) for k,v in
            (("wave_2",1),("level_2",.7),("detune",23),("unison",2),("noise_mix",.18))] +
            chord([45,52,57,60]) + [event(.4,"parameter","width_2",.18),
            event(.7,"parameter","brightness",.2),event(.9,"bend",value=.7),event(1.15,"bend")],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    make_fixtures = commands.add_parser("fixtures")
    make_fixtures.add_argument("directory", type=Path)
    render = commands.add_parser("render")
    render.add_argument("events", type=Path)
    render.add_argument("output", type=Path)
    render.add_argument("--build", type=Path, default=ROOT / "build/optimized")
    render.add_argument("--rate", type=int, choices=RATES, default=48000)
    render.add_argument("--duration", type=float, default=2)
    render.add_argument("--seed", type=int, default=0x12345678)
    render.add_argument("--synth-preset", default="analog-robot")
    render.add_argument("--vocoder-preset")
    render.add_argument("--modulator", type=Path)
    render.add_argument("--voicing", choices=VOICINGS)
    for name in ("metrics", "trace", "carrier-out", "events-out"):
        render.add_argument("--"+name, type=Path)
    args = parser.parse_args()
    try:
        if args.command == "fixtures":
            args.directory.mkdir(parents=True, exist_ok=True)
            for name, events in fixtures().items():
                (args.directory / (name+".json")).write_text(json.dumps(events, indent=2)+"\n", encoding="utf-8")
            return
        if not math.isfinite(args.duration) or not 1 <= round(args.duration*args.rate) < 2**32:
            raise ValueError("Invalid render duration.")
        if not 0 <= args.seed < 2**32:
            raise ValueError("Seed must fit uint32.")
        if not args.modulator and (args.vocoder_preset or args.voicing or args.trace):
            raise ValueError("Vocoder options require --modulator.")
        report = json.dumps(render_synth(args), indent=2)
        if args.metrics:
            args.metrics.write_text(report+"\n", encoding="utf-8")
        else:
            print(report)
    except (OSError, ValueError, RuntimeError, OverflowError, TypeError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
