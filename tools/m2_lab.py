#!/usr/bin/env python3
"""Generate M2 listening, articulation, level and filter comparisons."""
import argparse
from array import array
import csv
import json
import math
from pathlib import Path
import random
import shutil
import subprocess

from lab import ROOT, read_wav, render, write_wav

RATE = 48000
NAMES = ("classic", "vintage", "precision")
FIXTURES = {
    "vowels":"harmonic", "vowel-transition":"chord", "fricative":"harmonic",
    "plosive":"guitar", "synthetic-speech":"guitar", "background":"harmonic",
    "impulse":"harmonic", "percussion":"chord"
}


def build_sources(directory):
    """Additive vowels, deterministic bursts and three independent carriers."""
    rng = random.Random(222)
    duration = 2
    vowels = [(730,1090,2440), (310,2300,3000), (355,890,2410)]
    weights = [
        [sum(math.exp(-0.5*((120*k-f)/width)**2)*level
             for f,width,level in zip(formants,(115,190,230),(.35,.20,.10)))/math.sqrt(k)
         for k in range(1,27)]
        for formants in vowels
    ]
    data = {name:array("f") for name in (*FIXTURES, "harmonic", "chord", "guitar", "noise-carrier")}
    previous = 0.0
    for i in range(duration * RATE):
        t = i/RATE
        syllable = t % 0.5
        position = min(1.999, t)
        blend = position % 1.0
        first = int(position)
        white = rng.uniform(-1,1)
        air = 0.5*(white-previous)
        previous = white
        phases = [math.sin(math.tau*120*k*t) for k in range(1,27)]
        voiced = sum(a*b for a,b in zip(weights[first], phases))
        shifted = sum((a+(b-a)*blend)*phase
                      for a,b,phase in zip(weights[first],weights[first+1],phases))
        syllable_gate = math.sin(math.pi*syllable/0.5)**2
        fricative = 0.39*air*math.sin(math.pi*(syllable-0.25)/0.22)**2 if 0.25 <= syllable < 0.47 else 0
        plosive = 0.8*air*math.exp(-syllable/0.007) if syllable < 0.025 else 0
        kick = 0.55*math.sin(math.tau*(60*syllable+2*(1-math.exp(-syllable/0.02))))*math.exp(-syllable/0.055)
        data["vowels"].append(0.75*voiced)
        data["vowel-transition"].append(0.75*shifted)
        data["fricative"].append(fricative)
        data["plosive"].append(plosive)
        data["synthetic-speech"].append(0.8*shifted*syllable_gate + fricative + plosive)
        data["background"].append(0.004*air)
        data["impulse"].append(0.8 if i == RATE//2 else 0)
        data["percussion"].append(kick + 0.3*air*math.exp(-(t%0.25)/0.027))
        data["noise-carrier"].append(0.42*white)
        data["harmonic"].append(0.58*(2*(110*t%1)-1))
        data["chord"].append(sum(0.2*(2*(f*t%1)-1) for f in (110,138.591,164.814)))
        picked = t%0.25
        guitar = sum(math.sin(math.tau*110*k*t)*math.exp(-picked*(2+k*.6))/k
                     for k in range(1,13))
        data["guitar"].append(0.34*guitar)
    for name,samples in data.items():
        write_wav(directory/f"{name}.wav",RATE,samples)
    if shutil.which("ffmpeg"):
        target = directory/"flite-speech.wav"
        result = subprocess.run(["ffmpeg","-hide_banner","-loglevel","error","-y","-f","lavfi",
                                 "-i","flite=text=Quick bright consonants shift into soft vowels.:voice=slt",
                                 "-ar",str(RATE),"-ac","1","-t","2",str(target)],
                                capture_output=True)
        if result.returncode and target.exists():
            target.unlink()
        return result.returncode == 0
    return False


def save_csv(path, rows):
    with path.open("w", newline="") as handle:
        writer = csv.DictWriter(handle,fieldnames=list(rows[0]),lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def analyze_filters(directory):
    names = ("classic","vintage","precision")
    bands, coverage = [], []
    for rate in (32000,44100,48000,96000):
        path = directory/f"filters-{rate}.csv"
        grouped = {}
        with path.open() as handle:
            for row in csv.DictReader(handle):
                key = int(row["voicing"]), int(row["band"])
                grouped.setdefault(key,[]).append({k:float(val) for k,val in row.items()})
        for (voice,band), samples in grouped.items():
            center = samples[-1]
            points = [s["frequency_hz"] for s in samples[:-1] if s["magnitude"] >= 2**-.5*center["magnitude"]]
            reject = min(samples[:-1],key=lambda s: abs(s["frequency_hz"]-center["center_hz"]*.5))
            bands.append(dict(sample_rate=rate,voicing=names[voice],band=band,
                              center_hz=center["center_hz"],center_gain=center["magnitude"],
                              bandwidth_hz=round(max(points)-min(points),4),delay_ms=center["delay_ms"],
                              half_center_db=round(20*math.log10(reject["magnitude"]),4),
                              static_weight=center["static_weight"]))
        for voice,name in enumerate(names):
            voice_bands = [samples for (v,_),samples in grouped.items() if v == voice]
            centers = [samples[-1]["center_hz"] for samples in voice_bands]
            envelope = [max(row["magnitude"] for row in rows) for rows in zip(*[s[:-1] for s in voice_bands])]
            in_band = [y for x,y in zip(voice_bands[0],envelope) if 150 <= x["frequency_hz"] <= 7000]
            midpoint = []
            for low,high in zip(centers,centers[1:]):
                f = math.sqrt(low*high)
                i = min(range(len(envelope)),key=lambda i: abs(voice_bands[0][i]["frequency_hz"]-f))
                midpoint.append(envelope[i])
            coverage.append(dict(sample_rate=rate,voicing=name,
                                 min_strongest_150_7000=round(min(in_band),6),
                                 mean_adjacent_midpoint=round(sum(midpoint)/len(midpoint),6)))
    save_csv(directory/"filter-summary.csv",bands)
    save_csv(directory/"coverage.csv",coverage)


def control_rate(directory):
    """Compare held normalized envelopes on a deterministic amplitude trajectory."""
    frames = RATE//3
    exact = []
    for i in range(frames):
        t = i/RATE
        e = [0.02 + 0.22*math.exp(-max(0,t-k*0.008)/0.025)*(t >= k*0.008)
             + 0.1*(0.5+0.5*math.sin(math.tau*(2+k*.25)*t))**3 for k in range(20)]
        avg = sum(e)/len(e)
        gains = [1+.65*.75*(v-avg)/(v+avg+1e-8) for v in e]
        normalization = sum(e)/sum(x*g for x,g in zip(e,gains))
        exact.append(([g*normalization for g in gains],e))
    rows = []
    for fs in (750,1500,3000,RATE):
        step = RATE//fs
        peak = power = reference = 0
        for i,(g,e) in enumerate(exact):
            held = exact[(i//step)*step][0]
            for a,b,x in zip(g,held,e):
                error = (a-b)*x
                peak = max(peak,abs(error))
                power += error*error
                reference += (a*x)**2
        rows.append(dict(control_hz=fs,peak_envelope_error=peak,relative_rms=math.sqrt(power/reference)))
    save_csv(directory/"control-rate.csv",rows)


def run(directory):
    directory.mkdir(parents=True,exist_ok=True)
    sources = directory/"sources"
    originals = directory/"original"
    matched = directory/"matched"
    traces = directory/"traces"
    for folder in (sources,originals,matched,traces):
        folder.mkdir(exist_ok=True)
    speech = build_sources(sources)
    fixtures = FIXTURES | ({"flite-speech":"guitar"} if speech else {})
    specs = [(fixture, voice, "reference", "A", []) for fixture in fixtures for voice in NAMES]
    for fixture in ("vowels","fricative","plosive","background","synthetic-speech"):
        for mode,settings in (
            ("banded",["banded_noise=1"]),
            ("articulation",["articulation=1"]),
            ("consonant",["articulation=1","consonant_bypass=0.45"]),
        ):
            specs.append((fixture,"classic",mode,"A",settings))
    for voice in NAMES:
        for db in (-12,0,12):
            gain = 10**(db/20)
            settings = [f"mod_gain={gain}", f"carrier_gain={gain}", "rms=1", "preemphasis_shelf=1",
                        "articulation=1", "contrast=0.5", "dynamics=0.35", "consonant_bypass=0.45"]
            specs.append(("synthetic-speech",voice,f"inputs{db:+d}dB","A",settings))
    specs.extend(("synthetic-speech","classic","engine",engine,[]) for engine in ("L","B"))
    for control in ("mod_gain","carrier_gain"):
        for db in (-12,12):
            specs.append(("synthetic-speech","classic",f"{control}{db:+d}dB","A",[f"{control}={10**(db/20)}"]))
    for mode,detector in (("noise-carrier-banded","banded_noise=1"),("noise-carrier-articulation","articulation=1")):
        specs.append(("synthetic-speech","classic",mode,"A",
                      [detector,"consonant_bypass=0.45","preemphasis_shelf=1",
                       "presence=0.2","air=0.15","wet=0.75","dry=0.1"]))
    specs.append(("synthetic-speech","precision","protected-stress","B",
                  ["mod_gain=8","carrier_gain=8","makeup=8","contrast=1","dynamics=1",
                   "articulation=1","consonant_bypass=1","soft_clip=0","protection=1"]))
    report, summary = {}, []
    for fixture,voice,mode,engine,parameters in specs:
        key = f"{fixture}-{voice}-{engine}-{mode}"
        trace = traces/f"{key}.csv"
        metrics = render(ROOT/"build/optimized/render", sources/f"{fixture}.wav",
                         sources/f"{'noise-carrier' if mode.startswith('noise-carrier') else fixtures[fixture]}.wav",
                         originals/f"{key}.wav", engine, 305419896,
                         parameters,(3,120,50),voice,trace)
        with trace.open() as handle:
            records = list(csv.DictReader(handle))
        activity = [float(r["activity"]) for r in records]
        time_above = next((float(r["end_frame"])/RATE*1000 for r in records
                           if float(r["activity"]) >= 0.1),None)
        _, output = read_wav(originals/f"{key}.wav")
        peak_output_frame = max(range(len(output)), key=lambda i: abs(output[i]))
        summary.append(dict(fixture=fixture,voicing=voice,mode=mode,engine=engine,
                            modulator_rms=metrics["modulator"]["rms"],carrier_rms=metrics["carrier"]["rms"],
                            rms=metrics["output"]["rms"],peak=metrics["output"]["peak"],
                            crest=metrics["output"]["crest_factor"],
                            full_scale=metrics["output"]["at_or_above_full_scale"],
                            mean_activity=sum(activity)/len(activity),peak_activity=max(activity),
                            activity_above_point1_ms=time_above,output_peak_ms=round(1000*peak_output_frame/RATE,3)))
        report[key] = metrics
    for fixture in fixtures:
        keys = [key for key in report if key.startswith(fixture+"-")]
        classic = f"{fixture}-classic-A-reference"
        groups = {
            "voicing":[key for key in keys if key.endswith("-reference")],
            "articulation":[key for key in keys if key.endswith(("-banded","-articulation","-consonant"))
                            and "-noise-carrier-" not in key],
            "engine":[key for key in keys if key.endswith("-engine")],
        }
        for comparison,group in groups.items():
            if len(group) < 2:
                continue
            if comparison != "voicing":
                group.append(classic)
            levels = [report[key]["output"]["rms"] for key in group if report[key]["output"]["rms"] >= 1e-5]
            destination = matched/comparison
            destination.mkdir(exist_ok=True)
            for key in group:
                rms = report[key]["output"]["rms"]
                gain = min(levels)/rms if levels and rms >= 1e-5 else 1.0
                fs, samples = read_wav(originals/f"{key}.wav")
                write_wav(destination/f"{key}.wav",fs,(x*gain for x in samples))
                report[key].setdefault("listening_trim_db",{})[comparison] = 20*math.log10(gain)
    (directory/"results.json").write_text(json.dumps(report,indent=2)+"\n")
    save_csv(directory/"listening.csv",summary)
    control_rate(directory)
    analyze_filters(directory)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    run(args.directory)
