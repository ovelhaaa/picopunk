"""Validate factory presets, browser export schema, and native rendering."""
import json
from pathlib import Path
import tempfile
import subprocess
import sys

from lab import ROOT, fixtures, preset_parameters, preset_settings, write_wav

library = json.loads((ROOT/"web/presets.json").read_text())
assert library["version"] == 1
assert len(library["presets"]) == 12
assert len({preset["id"] for preset in library["presets"]}) == len(library["presets"])


def render_cli(modulator, carrier, output, *options):
    result = subprocess.run([sys.executable, str(ROOT/"tools/lab.py"), "render",
                             str(modulator), str(carrier), str(output), "--seed", "42",
                             *options], check=True, capture_output=True, text=True)
    return json.loads(result.stdout)

with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    source = path/"silence.wav"
    output = path/"out.wav"
    export = path/"export.json"
    write_wav(source,48000,[0]*64)
    for preset in library["presets"]:
        config = preset_settings(preset["id"])
        export.write_text(json.dumps({"version":1,"settings":config}))
        assert preset_settings(str(export)) == config
        voice = ("classic","vintage","precision")[config["voice-layout"]]
        data = render_cli(source, source, output, "--preset", preset["id"])
        assert data["engine"] == "LAB"[config["engine"]]
        assert data["voicing"] == voice
        assert data["attack_release_ms"] == [config[key] for key in
                                              ("slider-attack","slider-rel-low","slider-rel-high")]
        assert data["frames"] == 64 and data["output"]["rms"] == 0
        assert len(data["mean_envelope_at_block_ends"]) == (10 if voice == "vintage" else 20)
    # A non-silent fixture detects incorrect envelope defaults, not just schema errors.
    m, c = fixtures(48000, 12000, "am")
    modulator, carrier = path/"mod.wav", path/"carrier.wav"
    write_wav(modulator, 48000, m)
    write_wav(carrier, 48000, c)
    config = preset_settings("percussive-spectra")
    times = [config[key] for key in ("slider-attack","slider-rel-low","slider-rel-high")]
    assert times != [3, 120, 50]
    engine = "LAB"[config["engine"]]
    voice = ("classic","vintage","precision")[config["voice-layout"]]
    explicit = path/"explicit.wav"
    data = render_cli(modulator, carrier, output, "--preset", "percussive-spectra")
    options = [arg for param in preset_parameters(config) for arg in ("--param", param)]
    expected = render_cli(modulator, carrier, explicit, "--engine", engine,
                          "--voicing", voice, "--times", *map(str, times), *options)
    assert data["output"]["rms"] > 0
    assert data == expected and output.read_bytes() == explicit.read_bytes()

    for invalid in [
        {"version":2,"settings":config},
        {"version":1,"settings":config | {"contrast":2}},
        {"version":1,"settings":config | {"slider-rel-low":43}},
        {"version":1,"settings":config | {"unknown":0}},
    ]:
        export.write_text(json.dumps(invalid))
        try:
            preset_settings(str(export))
        except ValueError:
            continue
        raise AssertionError("Invalid preset accepted")
print("12 unique factory presets, JSON roundtrip, invalid imports and CLI rendering passed")
