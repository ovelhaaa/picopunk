#!/usr/bin/env python3
"""PCM WAV rendering and reproducible listening fixtures for PicoPunk M1."""
import argparse
from array import array
import json
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import wave

ROOT = Path(__file__).resolve().parents[1]
ENGINES = {"L": 0, "A": 1, "B": 2}
VOICINGS = {"classic": 0, "vintage": 1, "precision": 2}
PRESET_FIELDS = {
    "engine": (0, 2), "voice-layout": (0, 2), "detector": (0, 1), "noise-mode": (0, 2),
    "saturation": (0, 1), "bypass": (0, 1), "protection": (0, 1),
    "mod-gain": (-24, 18), "car-gain": (-24, 18), "makeup": (-24, 18), "output": (-48, 12),
    "body": (-6, 6), "presence": (-6, 6), "air": (-6, 6),
    "slider-attack": (0.5, 50), "slider-rel-low": (10, 500), "slider-rel-high": (10, 500),
    "slider-wet": (0, 1), "slider-dry": (0, 1), "slider-sibilance": (0, 1),
    "slider-preemph": (0, 0.95), "noise-amount": (0, 1), "contrast": (-1, 1),
    "dynamics": (-1, 1), "consonant": (0, 1), "response": (0, 3), "pre-filter": (0, 1),
}
DISCRETE_FIELDS = ("engine", "voice-layout", "detector", "noise-mode", "saturation", "bypass",
                   "protection", "response", "pre-filter")


def preset_settings(name):
    library = json.loads((ROOT / "web/presets.json").read_text())
    item = next((entry for entry in library["presets"] if entry["id"] == name), None)
    if item is None:
        item = json.loads(Path(name).read_text())
        if not isinstance(item, dict) or item.get("version") != 1:
            raise ValueError("Expected a version 1 PicoPunk preset.")
    settings = item.get("settings")
    if not isinstance(settings, dict) or settings.keys() != PRESET_FIELDS.keys():
        raise ValueError("Preset must contain the complete settings object.")
    for key, (low, high) in PRESET_FIELDS.items():
        n = settings[key]
        if type(n) not in (int, float) or not math.isfinite(n) or not low <= n <= high:
            raise ValueError(f"Invalid preset parameter {key}.")
        if key in DISCRETE_FIELDS and n != int(n):
            raise ValueError(f"Invalid preset choice {key}.")
        if key not in DISCRETE_FIELDS and key != "consonant":
            step = {"slider-attack": 0.5, "slider-rel-low": 5, "slider-rel-high": 5}.get(key, 0.01)
            position = (n-low)/step
            if abs(position-round(position)) >= 1e-8:
                raise ValueError(f"Preset parameter {key} is outside the control step grid.")
    if settings["consonant"] not in (0, 0.45, 1):
        raise ValueError("Invalid Consonant Bypass mode.")
    return settings


def preset_parameters(s):
    levels = {"mod_gain":s["mod-gain"], "carrier_gain":s["car-gain"], "makeup":s["makeup"],
              "output_gain":s["output"]}
    values = {key:10**(db/20) for key,db in levels.items()}
    values.update({key:10**(s[key]/20)-1 for key in ("body","presence","air")})
    values.update(rms=s["detector"], banded_noise=int(s["noise-mode"] == 1),
                  articulation=int(s["noise-mode"] == 2), soft_clip=s["saturation"],
                  bypass=s["bypass"], protection=s["protection"], noise_amount=s["noise-amount"],
                  contrast=s["contrast"], dynamics=s["dynamics"], consonant_bypass=s["consonant"],
                  preemphasis_shelf=s["pre-filter"], envelope_response=s["response"],
                  wet=s["slider-wet"], dry=s["slider-dry"], sibilance=s["slider-sibilance"],
                  preemphasis=s["slider-preemph"])
    return [f"{key}={value}" for key,value in values.items()]


def read_wav(path):
    with wave.open(str(path), "rb") as wav:
        rate, channels, width = wav.getframerate(), wav.getnchannels(), wav.getsampwidth()
        raw = wav.readframes(wav.getnframes())
    samples = array("f")
    for offset in range(0, len(raw), channels * width):
        frame = [int.from_bytes(raw[i:i + width], "little", signed=width != 1)
                 for i in range(offset, offset + channels * width, width)]
        zero = 128 if width == 1 else 0
        samples.append((sum(frame) / channels - zero) / (1 << (width * 8 - 1)))
    return rate, samples


def write_wav(path, rate, samples, width=2):
    if width not in (2, 3):
        raise ValueError("Expected 16-bit or 24-bit PCM.")
    full_scale = 1 << (8 * width - 1)
    values = (max(-full_scale, min(full_scale-1, round(x * full_scale))) for x in samples)
    if width == 2:
        pcm = array("h", values)
        if sys.byteorder != "little":
            pcm.byteswap()
        data = pcm.tobytes()
    else:
        data = b"".join(x.to_bytes(width, "little", signed=True) for x in values)
    with wave.open(str(path), "wb") as wav:
        wav.setparams((1, width, rate, len(data)//width, "NONE", ""))
        wav.writeframes(data)


def spectrum(samples, rate):
    """Relative power in octave intervals, estimated from up to eight Hann windows."""
    size = 2048
    edges = [0, 125, 250, 500, 1000, 2000, 4000, 8000, 16000, rate / 2]
    edges = sorted(set(min(x, rate / 2) for x in edges))
    sums = [0.0] * (len(edges) - 1)
    ordering = [int(f"{i:011b}"[::-1], 2) for i in range(size)]
    window = [0.5 - 0.5 * math.cos(math.tau * i / size) for i in range(size)]
    for block in range(8):
        offset = max(0, len(samples) - size) * block // 7
        data = [samples[offset+i] * window[i] if offset+i < len(samples) else 0.0 for i in ordering]
        width = 2
        while width <= size:
            half = width // 2
            for i in range(half):
                rotation = complex(math.cos(math.tau*i/width), -math.sin(math.tau*i/width))
                for start in range(i, size, width):
                    first, second = data[start], data[start+half] * rotation
                    data[start], data[start+half] = first+second, first-second
            width *= 2
        band = 0
        for i, component in enumerate(data[:size//2+1]):
            hz = i * rate / size
            while band + 1 < len(sums) and hz >= edges[band+1]:
                band += 1
            sums[band] += (1 if i in (0, size // 2) else 2) * abs(component)**2
    total = sum(sums)
    return {f"{a:g}-{b:g}": power/total if total else 0
            for a, b, power in zip(edges, edges[1:], sums)}


def metrics(samples):
    peak = max(map(abs, samples), default=0)
    rms = math.sqrt(math.fsum(x*x for x in samples) / max(1, len(samples)))
    return {"peak": peak, "rms": rms, "crest_factor": peak/rms if rms else None,
            "at_or_above_full_scale": sum(abs(x) >= 1 for x in samples)}


def render(executable, modulator, carrier, output, engine, seed, parameters, times,
           voicing="classic", trace=None):
    rate, m = read_wav(modulator)
    carrier_rate, c = read_wav(carrier)
    if rate != carrier_rate:
        raise ValueError("WAV sample rates must match. Resample explicitly before rendering.")
    return render_samples(executable, rate, m, c, output, engine, seed, parameters, times, voicing, trace)


def native_program(executable):
    executable = Path(executable)
    if os.name == "nt" and not executable.suffix:
        return executable.with_suffix(".exe")
    return executable


def render_samples(executable, rate, m, c, output, engine, seed, parameters, times,
                   voicing="classic", trace=None, wav_width=2):
    frames = min(len(m), len(c))
    if not frames:
        raise ValueError("Both WAV inputs must contain samples.")
    m, c = m[:frames], c[:frames]
    interleaved = array("f", [0]) * (2 * frames)
    interleaved[0::2], interleaved[1::2] = m, c
    command = [str(native_program(executable)), str(rate), str(seed), *map(str, times),
               f"engine={ENGINES[engine]}", f"voicing={VOICINGS[voicing]}", *parameters]
    env = os.environ.copy()
    env.pop("PICOPUNK_RENDER_TRACE", None)
    if trace:
        env["PICOPUNK_RENDER_TRACE"] = str(trace)
    result = subprocess.run(command, input=interleaved.tobytes(), capture_output=True, env=env)
    if result.returncode:
        raise RuntimeError(result.stderr.decode().strip())
    y = array("f")
    y.frombytes(result.stdout)
    if len(y) != frames:
        raise RuntimeError("Unexpected output length")
    write_wav(output, rate, y, wav_width)
    return {"sample_rate": rate, "frames": frames, "engine": engine, "voicing": voicing, "seed": seed or 0x12345678, "requested_seed": seed,
            "parameters": parameters, "attack_release_ms": times,
            "modulator": metrics(m), "carrier": metrics(c), "output": metrics(y),
            "spectral_power_fraction": spectrum(y, rate),
            "mean_envelope_at_block_ends": json.loads(result.stderr)}


def fixtures(rate, length, name):
    rng = random.Random(244)
    pink = [0.0] * 3
    m, c = [], []
    for i in range(length):
        t = i / rate
        def sine(hz):
            return math.sin(math.tau * hz * t)
        def saw(hz):
            return 2 * (hz*t % 1) - 1
        def square(hz):
            return 1 if hz*t % 1 < 0.5 else -1
        white = rng.uniform(-1, 1)
        for k, a in enumerate((0.997, 0.97, 0.75)):
            pink[k] = a*pink[k] + (1-a)*white
        syllable = t % 0.5
        en = math.sin(math.pi * syllable / 0.5)**2
        vowel = 0.23*sine(120) + 0.17*sine(720) + 0.11*sine(1320) + 0.06*sine(2520)
        if name == "sine":
            mod, car = 0.45*sine(800), 0.6*sine(800)
        elif name == "multitone":
            mod, car = 0.2*(sine(180)+sine(720)+sine(2400)), 0.6*square(120)
        elif name == "white":
            mod, car = 0.4*white, 0.6*saw(110)
        elif name == "pink":
            mod, car = sum(pink)*0.6, 0.45*saw(110)+0.2*saw(220)
        elif name == "saw":
            mod, car = 0.5*saw(125), 0.5*square(125)
        elif name == "am":
            mod = (0.55+0.45*sine(3))*(0.45*sine(180)+0.25*sine(720)+0.18*sine(2400))
            car = 0.7*saw(110)
        else:
            mod, car = en*(vowel if syllable < 0.34 else 0.55*white*sine(4900)), 0.7*saw(120)
            if name == "fricative":
                mod, car = en*0.5*sine(6800), 0
        m.append(mod)
        c.append(car)
    return m, c


def compare(args):
    args.directory.mkdir(parents=True, exist_ok=True)
    results = {}
    for name in ("sine", "multitone", "white", "pink", "saw", "am", "voice_like", "fricative"):
        m, c = fixtures(args.rate, 2*args.rate, name)
        modulator = args.directory / f"{name}-mod.wav"
        carrier = args.directory / f"{name}-carrier.wav"
        write_wav(modulator, args.rate, m)
        write_wav(carrier, args.rate, c)
        results[name] = {}
        for engine in ENGINES:
            destination = args.directory / f"{name}-{engine}.wav"
            results[name][engine] = render(args.executable, modulator, carrier, destination,
                                           engine, args.seed, args.param, (3, 120, 50))
    (args.directory / "comparison.json").write_text(json.dumps(results, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, default=ROOT / "build/optimized/render")
    sub = parser.add_subparsers(dest="mode", required=True)
    render_parser = sub.add_parser("render")
    for name in ("modulator", "carrier", "output"):
        render_parser.add_argument(name, type=Path)
    render_parser.add_argument("--engine", choices=ENGINES)
    render_parser.add_argument("--voicing", choices=VOICINGS)
    render_parser.add_argument("--preset", help="Factory preset ID or path to a version 1 JSON export")
    render_parser.add_argument("--trace", type=Path, help="Write block-end articulation and envelopes as CSV")
    render_parser.add_argument("--metrics", type=Path)
    render_parser.add_argument("--times", type=float, nargs=3,
                               metavar=("ATTACK", "RELEASE_LOW", "RELEASE_HIGH"))
    compare_parser = sub.add_parser("compare")
    compare_parser.add_argument("directory", type=Path)
    compare_parser.add_argument("--rate", type=int, default=48000)
    for command in (render_parser, compare_parser):
        command.add_argument("--seed", type=int, default=305419896)
        command.add_argument("--param", action="append", default=[], metavar="NAME=VALUE")
    args = parser.parse_args()
    if any(item.partition("=")[0] in ("engine", "voicing") for item in args.param):
        parser.error("Select engine and voicing with --engine and --voicing.")
    if args.mode == "render" and args.times and not all(map(math.isfinite, args.times)):
        parser.error("Envelope times must be finite.")
    if not 0 <= args.seed < 2**32:
        parser.error("Seed must be an unsigned 32-bit integer.")
    try:
        if args.mode == "compare":
            compare(args)
        else:
            config = preset_settings(args.preset) if args.preset else None
            engine = args.engine or (list(ENGINES)[int(config["engine"])] if config else "L")
            voicing = args.voicing or (list(VOICINGS)[int(config["voice-layout"])] if config else "classic")
            times = args.times or (tuple(config[k] for k in
                    ("slider-attack", "slider-rel-low", "slider-rel-high")) if config else (3, 120, 50))
            parameters = (preset_parameters(config) if config else []) + args.param
            result = render(args.executable, args.modulator, args.carrier, args.output,
                            engine, args.seed, parameters, times, voicing, args.trace)
            report = json.dumps(result, indent=2)
            if args.metrics:
                args.metrics.write_text(report + "\n")
            else:
                print(report)
    except (OSError, ValueError, RuntimeError, wave.Error, EOFError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
