"""Validate factory presets, browser export schema, and native rendering."""
import json
from pathlib import Path
import tempfile

from lab import ROOT, preset_parameters, preset_settings, render, write_wav

library = json.loads((ROOT/"web/presets.json").read_text())
assert library["version"] == 1
assert len({preset["id"] for preset in library["presets"]}) == 12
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
        engine = "LAB"[config["engine"]]
        voice = ("classic","vintage","precision")[config["voice-layout"]]
        data = render(ROOT/"build/optimized/render",source,source,output,engine,42,
                      preset_parameters(config),
                      tuple(config[key] for key in ("slider-attack","slider-rel-low","slider-rel-high")),
                      voice)
        assert data["frames"] == 64 and data["output"]["rms"] == 0
        assert len(data["mean_envelope_at_block_ends"]) == (10 if voice == "vintage" else 20)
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
print("12 factory presets, JSON roundtrip, invalid imports and native rendering passed")
