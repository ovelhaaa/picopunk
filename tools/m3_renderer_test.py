"""Verify the generated catalog and musical renderer outputs."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from lab import ROOT, preset_settings, read_wav, write_wav
from m3_lab import CATALOG, RATES, fixtures, program, synthesize

build = ROOT / "build/optimized"
catalog = json.loads(subprocess.check_output([str(program(build,"m3_synth")),"catalog"]))
assert catalog == json.loads(CATALOG.read_text(encoding="utf-8"))
assert len({preset["id"] for preset in catalog["presets"]}) == len(catalog["presets"]) == 12
for rate in RATES:
    for name, events in fixtures().items():
        carrier, used = synthesize(build,rate,rate*2,"analog-robot",127,events)
        assert len(carrier) == rate*2 and max(map(abs,carrier)) > .03, name
        assert used == sorted(used,key=lambda e: e["sample"])
        if name == "automation":
            repeat, _ = synthesize(build,rate,rate*2,"analog-robot",127,events)
            changed, _ = synthesize(build,rate,rate*2,"analog-robot",128,events)
            assert carrier == repeat and carrier != changed

with tempfile.TemporaryDirectory() as temp:
    path = Path(temp)
    quiet = path/"quiet.wav"
    write_wav(quiet,48000,[0,-.00027,.00027],width=3)
    _, quiet_samples = read_wav(quiet)
    assert max(abs(x-y) for x,y in zip(quiet_samples,[0,-.00027,.00027])) <= 2**-24
    modulator = path/"mod.wav"
    output = path/"wet.wav"
    carrier = path/"carrier.wav"
    used = path/"used.json"
    events = path/"events.json"
    events.write_text(json.dumps([dict(sample=64,type="on",key=57,value=100)]))
    write_wav(modulator,48000,[float(i%17-8)/16 for i in range(4800)])
    command = [sys.executable,str(ROOT/"tools/m3_lab.py"),"render",str(events),str(output),
               "--duration",".1","--modulator",str(modulator),"--vocoder-preset","french-robot",
               "--synth-preset","precision-carrier","--seed","127","--carrier-out",str(carrier),
               "--events-out",str(used)]
    report = json.loads(subprocess.check_output(command))
    assert report["voicing"] == "precision" and report["frames"] == 4800
    assert report["output"]["rms"] > 0
    rate, direct = read_wav(carrier)
    assert rate == 48000 and not any(direct[:64]) and any(direct[64:])
    assert json.loads(used.read_text())[0]["sample"] == 64
    config = preset_settings("french-robot")
    config["engine"] = float(config["engine"])
    config["voice-layout"] = float(config["voice-layout"])
    exported = path/"float-preset.json"
    exported.write_text(json.dumps({"version":1,"settings":config}))
    command[command.index("--vocoder-preset")+1] = str(exported)
    original = output.read_bytes()
    float_report = json.loads(subprocess.check_output(command))
    assert float_report["engine"] == report["engine"] and float_report["voicing"] == report["voicing"]
    assert output.read_bytes() == original
    events.write_text(json.dumps([dict(sample=64,type="on",key=128,value=100)]))
    assert subprocess.run(command,capture_output=True).returncode != 0
print("M3 native catalog, four-rate musical fixtures, CLI carrier + Precision and invalid event passed")
