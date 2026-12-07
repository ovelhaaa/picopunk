const assert = require('node:assert/strict');
const {readFileSync} = require('node:fs');
const load = require('../web/vocoder.js');
const frames = 24576, quantum = 173;

// Same ordering as tools/m3_test.c, including the first out-of-order event.
const events = [
    [507,3,0,0,.71], [0,8,0,7,0], [0,0,0,48,91], [0,0,1,52,110],
    [19,0,0,55,78], [93,2,0,0,1], [179,1,0,48,0], [1841,8,0,11,0],
    [1842,0,0,48,119], [3012,7,0,11,.17], [6001,7,0,19,.5], [6010,7,0,22,2],
    [6011,0,0,57,97], [6012,0,0,64,99], [6013,0,0,69,100], [7181,1,1,52,0],
    [8121,2,0,0,0], [10001,9,0,0,2], [10001,15,0,1,4], [10001,15,0,2,7],
    [10050,0,0,46,91], [10411,0,1,53,91], [11435,1,0,46,0], [13037,1,1,53,0],
    [14401,5,17,0,0], [15009,7,0,20,.33], [15010,0,0,38,117], [19631,4,17,0,0]
];

function compare(wasm, native, start) {
    let peak = 0, power = 0;
    for (let i = 0; i < frames; ++i) {
        const error = wasm[i] - native.readFloatLE((start+i)*4);
        assert(Number.isFinite(error));
        peak = Math.max(peak, Math.abs(error));
        power += error * error;
    }
    const rms = Math.sqrt(power/frames);
    assert(peak <= 8e-5 && rms <= 9e-6, 'peak '+peak+' RMS '+rms);
    return peak;
}

(async () => {
    const w = await load();
    const buffer = w._malloc(4*quantum*3);
    assert(buffer);
    const base = buffer/4, c = buffer+4*quantum, y = c+4*quantum;
    for (const rate of [32000,44100,48000,96000]) {
        const native = readFileSync(process.argv[2]+'/m3-parity-'+rate+'.f32');
        assert.equal(native.length, frames*4*4);
        const s = w._wasm_carrier_create(rate);
        assert(s);
        w._wasm_carrier_seed(s,127);
        for (const e of events) assert(w._wasm_carrier_event(s,...e));
        const carrier = new Float32Array(frames);
        const output = new Float32Array(frames);
        for (let i = 0; i < frames; i += quantum) {
            const n = Math.min(quantum,frames-i);
            w._wasm_carrier_process(s,c,n);
            carrier.set(w.HEAPF32.subarray(c/4,c/4+n),i);
        }
        const peaks = [compare(carrier,native,0)];
        for (let layout = 0; layout < 3; ++layout) {
            const v = w._wasm_vocoder_create(rate);
            assert(v);
            for (const [k,val] of [[0,1],[15,1],[14,.35],[13,.5],[19,layout]])
                w._wasm_vocoder_set_control(v,k,val);
            w._wasm_vocoder_set_seed(v,127);
            for (let i = 0; i < frames; i += quantum) {
                const n = Math.min(quantum,frames-i);
                for (let j = 0; j < n; ++j) {
                    w.HEAPF32[base+j] = ((i+j)*49%127-63)/128;
                    w.HEAPF32[c/4+j] = carrier[i+j];
                }
                w._wasm_vocoder_process(v,buffer,c,y,n);
                output.set(w.HEAPF32.subarray(y/4,y/4+n),i);
            }
            peaks.push(compare(output,native,(layout+1)*frames));
            w._wasm_vocoder_destroy(v);
        }
        assert.equal(w._wasm_carrier_dropped(s),0);
        w._wasm_carrier_destroy(s);
        console.log(rate+' Hz M3 peak errors (carrier, Classic, Vintage, Precision) '+peaks.map(x => x.toExponential(3)).join(' '));
    }
    w._free(buffer);
})().catch(error => { console.error(error); process.exitCode = 1; });
