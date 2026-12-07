#!/usr/bin/env python3
"""Reproduce oscillator, gain staging and voicing measurements. Requires NumPy."""
import argparse
from array import array
import csv
import json
from pathlib import Path
import subprocess

import numpy as np

from lab import ROOT, metrics, read_wav, render_samples, write_wav
from m2_lab import build_sources, save_csv
from m3_lab import RATES, chord, event, program, synthesize

SEED = 305419896
RATE = 48000
NOTES = [45, 49, 52, 56, 59, 64, 67, 71]
WAVES = ("saw","pulse","triangle","sine","noise")
LAYOUTS = ("classic","vintage","precision")


def render_carrier(build, rate, notes, settings, events=None, duration=2):
    controls = {"gain":1, "phase":1} | settings
    parameters = [event(0,"parameter",k,v) for k,v in controls.items()]
    samples, used = synthesize(build,rate,round(duration*rate),"analog-robot",SEED,
                               parameters + (chord(notes) if events is None else events))
    return np.asarray(samples, dtype=np.float64), used


def ideal_shape(wave, rate, harmonics):
    bins = np.zeros(rate//2+1,dtype=complex)
    h = np.arange(1,len(harmonics)+1)
    if wave == "saw":
        bins[harmonics] = 1j*rate/(np.pi*h)
    elif wave == "pulse":
        bins[harmonics[::2]] = -2j*rate/(np.pi*h[::2])
    elif wave == "triangle":
        bins[harmonics[::2]] = -4*rate/(np.pi*h[::2])**2
    elif wave == "sine":
        bins[harmonics[0]] = -.5j*rate
    return np.fft.irfft(bins,n=rate)


def oscillator_measurements(build, directory):
    rows = []
    for rate in RATES:
        clock = np.arange(rate)
        for note in (33,69,105,117):
            hz = round(440*2**((note-69)/12))
            phase = (clock*hz % rate) / rate
            harmonics = np.arange(hz,rate/2,hz,dtype=int)
            harmonic_mask = np.isin(np.arange(rate//2+1),harmonics)
            naive = (2*phase-1,np.where(phase < .5,1,-1),1-4*np.abs(phase-.5),np.sin(2*np.pi*phase))
            for w,wave in enumerate(WAVES):
                native,_ = render_carrier(build,rate,[note],{"wave_1":w})
                variants = {"native": native[rate//2:rate+rate//2] / .11}
                if wave != "noise":
                    variants["naive"] = naive[w]
                    variants["additive"] = ideal_shape(wave, rate, harmonics)
                for method,signal in variants.items():
                    spectrum = np.abs(np.fft.rfft(signal))**2
                    spectrum[0] = 0
                    spectrum[-1] *= .5
                    native_metrics = metrics(signal)
                    rows.append(dict(rate=rate,note=note,wave=wave,method=method,
                        fundamental_hz=int(np.argmax(spectrum)) if wave != "noise" else "",
                        harmonic_2_dbc=10*np.log10(max(spectrum[2*hz],1e-30)/spectrum[hz]) if wave != "noise" else "",
                        harmonic_3_dbc=10*np.log10(max(spectrum[3*hz],1e-30)/spectrum[hz]) if wave != "noise" and 3*hz < rate/2 else "",
                        nonharmonic_fraction=float(spectrum[~harmonic_mask].sum()/spectrum.sum()) if wave != "noise" else "",
                        dc=float(signal.mean()),rms=native_metrics["rms"],peak=native_metrics["peak"],
                        crest=native_metrics["crest_factor"]))
    save_csv(directory/"oscillators.csv",rows)


def gain_measurements(build, directory):
    rows = []
    for mode in range(3):
        for count,unison in [(1,0),(2,0),(3,0),(4,0),(6,0),(8,0),(6,1),(4,2)]:
            keys = NOTES[:count]
            events = chord(keys[:1],0,1.45) + chord(keys[1:],.55,1.45)
            events += [event(1.11,"on",key,100) for key in keys]
            c,_ = render_carrier(build,RATE,keys,{"gain_mode":mode,"unison":unison,
                "detune":19 if unison else 0,"level_2":.6,"wave_2":0},events)
            stats = metrics(c)
            rms = lambda start,stop: float(np.sqrt(np.mean(c[round(start*RATE):round(stop*RATE)]**2)))
            rows.append(dict(mode=mode,notes=count,unison=unison,peak=stats["peak"],rms=stats["rms"],
                headroom_db=-20*np.log10(stats["peak"]),solo_rms=rms(.3,.5),
                chord_rms=rms(.8,1.05),retrigger_rms=rms(1.11,1.23),release_rms=rms(1.45,1.55),
                max_adjacent_step=float(np.max(np.abs(np.diff(c))))))
    save_csv(directory/"gain.csv",rows)


def filter_responses(build):
    data = subprocess.check_output([str(program(build,"m2_measure")),"filters",str(RATE)],text=True)
    bands = {}
    for row in csv.DictReader(data.splitlines()):
        key = int(row["voicing"]),int(row["band"])
        bands.setdefault(key,[]).append([float(row["frequency_hz"]),float(row["magnitude"])])
    result = {layout:[] for layout in LAYOUTS}
    for (layout,band), response in sorted(bands.items()):
        f,m = np.array(sorted(response)).T
        result[LAYOUTS[layout]].append((band,f,m))
    return result


def voicing_measurements(build, directory):
    configs = {
        "sine":([45],{"wave_1":3}),"triangle":([45],{"wave_1":2}),
        "pulse":([45],{"wave_1":1}),"saw":([45],{}),
        "dual-saw":([45],{"wave_2":0,"level_2":.65,"detune":14}),
        "saw-pulse":([45],{"wave_2":1,"level_2":.65,"width_2":.27}),
        "ensemble":(NOTES[:4],{"unison":1,"wave_2":0,"level_2":.65,"detune":19}),
        "supersaw":(NOTES[:4],{"unison":2,"wave_2":0,"level_2":.65,"detune":26}),
        "saw-noise":([45],{"noise_mix":.2,"noise_tone":.65}),
        "chord-low":(NOTES[:4],{}),"chord-high":([n+12 for n in NOTES[:4]],{})
    }
    for folder in ("sources","carrier","original","matched","traces","events"):
        (directory/folder).mkdir(exist_ok=True)
    build_sources(directory/"sources")
    _,speech = read_wav(directory/"sources/synthetic-speech.wav")
    _,m2_reference = read_wav(directory/"sources/guitar.wav")
    responses = filter_responses(build)
    rows, band_rows = [], []
    carriers = {"m2-guitar": np.asarray(m2_reference,dtype=np.float64)}
    for name,(notes,settings) in configs.items():
        carriers[name],used = render_carrier(build,RATE,notes,{"phase":0} | settings)
        (directory/"events"/f"{name}.json").write_text(json.dumps(used,indent=2)+"\n",encoding="utf-8")
    for name,carrier in carriers.items():
        write_wav(directory/"carrier"/f"{name}.wav",RATE,carrier)
        steady = carrier[RATE//2:RATE+RATE//2]
        window = np.hanning(len(steady))
        energy = 2*np.abs(np.fft.rfft(steady*window))**2/(len(steady)*np.sum(window**2))
        energy[[0,-1]] *= .5
        hz = np.fft.rfftfreq(len(window),1/RATE)
        for layout in LAYOUTS:
            bands = [float(np.sum(energy*np.interp(hz,f,m,left=0,right=0)**2))
                     for _,f,m in responses[layout]]
            maximum = max(bands)
            for i,power in enumerate(bands):
                band_rows.append(dict(carrier=name,voicing=layout,band=i,power=power,
                    relative_db=10*np.log10(max(1e-30,power)/maximum)))
            for level in (-12,0,12):
                key = f"{name}-{layout}-{level:+}"
                trace = directory/"traces"/f"{key}.csv"
                result = render_samples(program(build,"render"),RATE,speech,array("f",carrier),
                    directory/"original"/f"{key}.wav","A",SEED,
                    ["articulation=1","sibilance=.4",f"mod_gain={10**(level/20)}"],
                    (3,120,50),layout,trace,wav_width=3)
                with trace.open() as handle:
                    activity = [float(r["activity"]) for r in csv.DictReader(handle)]
                stats = result["output"]
                rows.append(dict(carrier=name,voicing=layout,modulator_gain_db=level,
                    carrier_rms=result["carrier"]["rms"],band_peak_rms=np.sqrt(maximum),
                    weak_bands=sum(p<maximum*.001 for p in bands),bands=len(bands),
                    rms=stats["rms"],peak=stats["peak"],crest=stats["crest_factor"],
                    headroom_db=-20*np.log10(stats["peak"]),full_scale=stats["at_or_above_full_scale"],
                    mean_activity=np.mean(activity),peak_activity=max(activity)))
    # A common listening level with peak headroom in every nominal-level version.
    matches = [row for row in rows if row["modulator_gain_db"] == 0 and row["rms"] >= 1e-5]
    target = min(10**(-24/20), .75 * min(row["rms"]/row["peak"] for row in matches))
    for row in rows:
        row["listening_trim_db"] = ""
    for row in matches:
        name = f"{row['carrier']}-{row['voicing']}-+0.wav"
        _,original = read_wav(directory/"original"/name)
        ratio = target/row["rms"]
        write_wav(directory/"matched"/name,RATE,(x*ratio for x in original))
        row["listening_trim_db"] = 20*np.log10(ratio)
    save_csv(directory/"voicings.csv",rows)
    save_csv(directory/"carrier-bands.csv",band_rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory",type=Path)
    parser.add_argument("--build",type=Path,default=ROOT/"build/optimized")
    args = parser.parse_args()
    args.directory.mkdir(parents=True,exist_ok=True)
    oscillator_measurements(args.build,args.directory)
    gain_measurements(args.build,args.directory)
    voicing_measurements(args.build,args.directory)
