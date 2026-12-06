const assert = require('node:assert/strict');
const {readFileSync} = require('node:fs');
const vm = require('node:vm');

let Processor;
class AudioWorkletProcessor {
    constructor() {
        this.events = [];
        this.port = {postMessage: data => this.events.push(structuredClone(data))};
    }
}
vm.runInNewContext(readFileSync('web/vocoder_processor.js', 'utf8'), {
    AudioWorkletProcessor, sampleRate: 48000, VocoderModule: require('../web/vocoder.js'),
    registerProcessor: (_,s) => { Processor = s; }
});

async function render(module, quanta) {
    const processor = new Processor();
    const send = data => processor.port.onmessage({data});
    const pending = processor.init(module);
    send({type:'init',module});
    await pending;
    const events = processor.events;
    assert.deepEqual(events.map(event => event.type), ['ready']);
    assert(processor.pointer && processor.buffer);
    send({
        type:'settings', id:7,
        controls:[2,1,1,0,0,1,1,1,0,0,0,0,1], envelope:[3,120,50],
        wet:1, dry:0, preemphasis:0.7, sibilance:1,
        internal:false, frequency:110, wave:0
    });
    send({type:'capture', id:4});
    const start = Math.round(0.35 * 48000), count = 3 * 48000;
    const output = new Float32Array(start + count + 50);
    for (let clock = 0, q = 0; clock < output.length; q++) {
        const length = Math.min(quanta[q % quanta.length], output.length-clock);
        const m = Float32Array.from({length}, (_,i) => 0.6*Math.sin((i+clock)*0.107));
        const c = Float32Array.from({length}, (_,i) => 0.7*Math.sin((i+clock)*0.107));
        const a = new Float32Array(length).fill(NaN), b = new Float32Array(length).fill(NaN);
        assert(processor.process([[m],[c]], [[a,b]]));
        assert.deepEqual(a,b);
        assert(a.every(Number.isFinite));
        output.set(a, clock);
        clock += length;
        if (clock < start+count) assert(!events.some(event => event.type === 'capture-result'));
        if (clock < start) assert(!events.some(event => event.type === 'settings-settled'));
    }
    assert(output.some(value => Math.abs(value) > 0.005));
    assert(events.some(e => e.type === 'meter'));
    const power = output.subarray(start,start+count).reduce((sum,y) => sum+y*y,0);
    assert.deepEqual(events.filter(e => e.type === 'capture-result'),
        [{type:'capture-result', id:4, rms:Math.sqrt(power/count)}]);
    assert.deepEqual(events.filter(e => e.type === 'settings-settled'), [{type:'settings-settled', id:7}]);

    processor.dispose();
    assert.equal(processor.pointer,0);
    assert.equal(processor.buffer,0);
    assert.equal(processor.process([],[]),false);
    return output;
}

(async () => {
    const module = await WebAssembly.compile(readFileSync('web/vocoder.wasm'));
    const reference = await render(module, [128]);
    assert.deepEqual(await render(module, [1,37,128,257,640,1024,678]), reference);

    const cancelled = new Processor();
    const ready = cancelled.init(module);
    cancelled.dispose();
    await ready;
    assert.equal(cancelled.pointer,0);
    assert.equal(cancelled.buffer,0);
    assert.notEqual(cancelled.state,'ready');
    console.log('Worklet quantum invariance, sample-counted capture and lifecycle passed');
})().catch(error => { console.error(error); process.exitCode = 1; });
