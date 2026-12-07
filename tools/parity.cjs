const assert = require('node:assert/strict');
const readParityFile = require('./parity_file.cjs');
const load = require('../web/vocoder.js');

(async () => {
    const w = await load();
    assert.equal(w._wasm_vocoder_create(16000), 0);
    const frames = 16384, block = 137;
    const base = w._malloc(block * 12);
    assert(base);
    const cptr = base + block * 4, optr = cptr + block * 4;
    const heap = w.HEAPF32;
    const m = new Float32Array(frames), c = new Float32Array(frames);
    let seed = 0x12345678;
    for (let i = 0; i < frames; i++) {
        seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5;
        m[i] = i < 1024 ? 0 : ((seed >>> 17)-16384)/65536 + (i%211-105)/512;
        c[i] = (i%337-168)/256;
    }
    m[1025] = NaN;
    c[3000] = Infinity;
    for (const rate of [32000,44100,48000,96000]) {
        const ref = readParityFile(`${process.argv[2]}/parity-${rate}.f32`,frames);
        const p = w._wasm_vocoder_create(rate);
        assert(p);
        const control = (k,v) => w._wasm_vocoder_set_control(p,k,v);
        let worst = 0, power = 0;
        for (let start = 0; start < frames; start += 4096) {
            if (start === 0) w._wasm_vocoder_set_seed(p,42);
            if (start === 4096) {
                control(0,1); control(1,1); control(2,1); control(3,0);
                w._wasm_vocoder_set_attack_release(p,12,100,60);
            }
            if (start === 8192) {
                control(0,2); control(9,-0.25); control(8,0.35); control(10,0.20);
                control(7,2); control(5,0.7); control(6,1.2);
                w._wasm_vocoder_set_output_gain(p,1.5);
                control(12,0.75);
                w._wasm_vocoder_set_preemphasis(p,0.2);
                w._wasm_vocoder_set_sibilance(p,0.6);
                w._wasm_vocoder_set_wet_dry(p,0.8,0.1);
            }
            if (start === 12288) control(4,1);
            for (let i = start; i < start+4096; i += block) {
                const count = Math.min(block,start+4096-i);
                heap.set(m.subarray(i,i+count),base/4);
                heap.set(c.subarray(i,i+count),cptr/4);
                w._wasm_vocoder_process(p,base,cptr,optr,count);
                for (let n = 0; n < count; n++) {
                    const error = heap[optr/4+n] - ref.readFloatLE(4*(i+n));
                    assert(Number.isFinite(error));
                    worst = Math.max(worst,Math.abs(error));
                    power += error*error;
                }
            }
        }
        w._wasm_vocoder_destroy(p);
        const rms = Math.sqrt(power/frames);
        console.log(`${rate} Hz: peak Δ=${worst.toExponential(5)}, RMS Δ=${rms.toExponential(5)}`);
        assert(worst <= 1e-4 && rms <= 2e-5);
    }
    w._free(base);
})().catch(error => { console.error(error); process.exitCode = 1; });
