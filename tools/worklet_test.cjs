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

    const metadata = new Processor();
    await metadata.init(module);
    const controls = [1,0,0,1,0,1,1,1,0,0,0,0,1,0,0,0,1,0,0,0,1];
    for (const [layout,bands,order] of [[1,10,2],[2,20,4],[0,20,2]]) {
        controls[19] = layout;
        metadata.settings({
            controls, envelope:[3,120,50], wet:1, dry:0, preemphasis:.7,
            sibilance:1, internal:false, frequency:110, wave:0
        });
        const block = new Float32Array(256);
        for (let i = 0; i < 16; i++) metadata.process([], [[block]]);
        assert(block.every(sample => sample === 0));
        const last = metadata.events.filter(event => event.type === 'meter').at(-1);
        assert.equal(last.voicing,layout);
        assert.equal(last.order,order);
        assert.equal(last.centers.length,20);
        for (let k = 0; k < bands; k++) {
            assert(Number.isFinite(last.centers[k]) && last.centers[k] > 0);
            if (k > 0) assert(last.centers[k] > last.centers[k-1]);
        }
        assert(last.centers.slice(bands).every(hz => hz === 0));
    }
    metadata.dispose();

    const cancelled = new Processor();
    const ready = cancelled.init(module);
    cancelled.dispose();
    await ready;
    assert.equal(cancelled.pointer,0);
    assert.equal(cancelled.buffer,0);
    assert.notEqual(cancelled.state,'ready');

    const musical = new Processor();
    await musical.init(module);
    const send = data => musical.port.onmessage({data});
    const m = Float32Array.from({length:256}, (_,i) => (i%7-3)/4);
    const block = new Float32Array(256);
    send({type:'settings',controls,envelope:[3,120,50],wet:1,dry:0,
        preemphasis:.7,sibilance:1,source:'synth',frequency:110,wave:0});
    for (let i = 0; i < 48; i++) musical.process([[m]],[[block]]);
    assert(musical.events.filter(e => e.type === 'meter').at(-1).peak[1] === 0);
    assert(block.some(sample => Math.abs(sample) > 1e-6)); // Vocoder sibilance without a played note.
    send({type:'route',route:1});
    send({type:'carrier-events',events:[[14,0,0,1],[0,0,48,100],[0,0,52,100],[0,0,55,100]]});
    send({type:'carrier-capture',id:12});
    for (let i = 0; i < 48; i++) musical.process([[m]],[[block]]);
    assert(block.some(sample => Math.abs(sample) > .01));
    assert.deepEqual(musical.events.find(e => e.type === 'carrier-captured'),
        {type:'carrier-captured',id:12,intervals:[0,4,7,-1,-1,-1,-1,-1]});
    assert.equal(musical.events.filter(e => e.type === 'meter').at(-1).synth[0],3);
    send({type:'carrier-events',events:Array.from({length:129}, () => [0,0,60,127])});
    for (let i = 0; i < 16; i++) musical.process([],[[block]]);
    assert(block.every(sample => sample === 0));
    assert.equal(musical.events.filter(e => e.type === 'meter').at(-1).dropped,129);
    musical.dispose();
    assert.equal(musical.synth,0);
    console.log('Worklet capture, lifecycle, monitor, synth, sibilance and overflow passed');
})().catch(error => { console.error(error); process.exitCode = 1; });
