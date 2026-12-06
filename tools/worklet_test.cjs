const assert = require('node:assert/strict');
const {readFileSync} = require('node:fs');
const vm = require('node:vm');

const events = [];
let Processor;
class AudioWorkletProcessor {
    constructor() {
        this.port = {postMessage: data => events.push(structuredClone(data))};
    }
}
vm.runInNewContext(readFileSync('web/vocoder_processor.js', 'utf8'), {
    AudioWorkletProcessor, sampleRate: 48000, VocoderModule: require('../web/vocoder.js'),
    registerProcessor: (_,s) => { Processor = s; }
});

(async () => {
    const module = await WebAssembly.compile(readFileSync('web/vocoder.wasm'));
    const processor = new Processor();
    const pending = processor.init(module);
    processor.port.onmessage({data:{type:'init',module}});
    await pending;
    assert.deepEqual(events.map(event => event.type), ['ready']);
    const {pointer, buffer} = processor;
    assert(pointer && buffer);

    processor.settings({
        controls:[2,1,1,0,0,1,1,1,0,0,0,0], envelope:[3,120,50],
        wet:1, dry:0, output:0.8, preemphasis:0.7, sibilance:1,
        internal:false, frequency:110, wave:0
    });
    let clock = 0, peak = 0;
    for (const length of [1,37,128,257,640,1024,678]) {
        const m = Float32Array.from({length}, (_,i) => 0.6*Math.sin((i+clock)*0.107));
        const c = Float32Array.from({length}, (_,i) => 0.7*Math.sin((i+clock)*0.107));
        const a = new Float32Array(length).fill(NaN), b = new Float32Array(length).fill(NaN);
        assert(processor.process([[m],[c]], [[a,b]]));
        assert.deepEqual(a,b);
        for (const value of a) {
            assert(Number.isFinite(value));
            peak = Math.max(peak,Math.abs(value));
        }
        clock += length;
    }
    assert(peak > 0.005);
    assert.equal(events.filter(e => e.type === 'meter').length, 1);
    processor.dispose();
    assert.equal(processor.pointer,0);
    assert.equal(processor.buffer,0);
    assert.equal(processor.process([],[]),false);

    const cancelled = new Processor();
    const ready = cancelled.init(module);
    cancelled.dispose();
    await ready;
    assert.equal(cancelled.pointer,0);
    assert.equal(cancelled.buffer,0);
    assert.notEqual(cancelled.state,'ready');
    console.log('Worklet variable quanta, metering and lifecycle passed');
})().catch(error => { console.error(error); process.exitCode = 1; });
