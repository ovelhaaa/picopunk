const assert = require('node:assert/strict');
const {readFileSync} = require('node:fs');
const build = process.argv[2];
const load = require('../web/vocoder.js');
const frames = 32768;

(async () => {
    const w = await load();
    const block = 137;
    const base = w._malloc(block*12);
    assert(base);
    const cptr = base+block*4, optr = cptr+block*4;
    const heap = w.HEAPF32;
    const m = new Float32Array(frames), c = new Float32Array(frames);
    for (let i = 0; i < frames; i++) {
        let signal = (i%61-30)/64;
        if (i < 4096) signal = 0;
        else if (i >= 8192 && i < 16384) signal = (i&511) < 32 ? (i*117%127-63)/128 : 0;
        else if (i >= 16384) signal = (i*209%251-125)/256;
        m[i] = signal;
        c[i] = (i%181-90)/128;
    }
    const times = [0,4096,8192,14000,14108,frames];
    for (const rate of [32000,44100,48000,96000]) {
        const p = w._wasm_vocoder_create(rate);
        assert(p);
        const native = readFileSync(build+'/m2-parity-'+rate+'.f32');
        assert.equal(native.length, frames*4);
        const set = (k,v) => w._wasm_vocoder_set_control(p,k,v);
        let peak = 0, power = 0;
        for (let stage = 0; stage < 5; stage++) {
            set(0,stage%3);
            set(19,[0,1,2,1,0][stage]);
            set(1,stage%2);
            set(15,+(stage===1 || stage===2));
            set(2,+(stage===3));
            set(16,.7);
            set(17,stage===2 ? .45 : 0);
            set(18,+(stage>0 && stage<4));
            set(13,[0,.75,-.6,1,0][stage]);
            set(14,[0,.5,-.5,1,0][stage]);
            set(20,stage%4);
            set(7,stage===3 ? 8 : 1);
            set(11,1);
            w._wasm_vocoder_set_attack_release(p,3,stage===3 ? 500 : 120,50);
            for (let i = times[stage]; i < times[stage+1]; i += block) {
                const count = Math.min(block,times[stage+1]-i);
                heap.set(m.subarray(i,i+count),base/4);
                heap.set(c.subarray(i,i+count),cptr/4);
                w._wasm_vocoder_process(p,base,cptr,optr,count);
                for (let k = 0; k < count; k++) {
                    const error = heap[optr/4+k]-native.readFloatLE((i+k)*4);
                    assert(Number.isFinite(error));
                    peak = Math.max(peak,Math.abs(error));
                    power += error*error;
                }
            }
        }
        w._wasm_vocoder_destroy(p);
        const rms = Math.sqrt(power/frames);
        console.log(rate+' Hz M2: peak Δ='+peak.toExponential(5)+', RMS Δ='+rms.toExponential(5));
        assert(peak <= 1e-4 && rms <= 2e-5);
    }
    w._free(base);
})().catch(error => { console.error(error); process.exitCode = 1; });
