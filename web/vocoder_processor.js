const CAPACITY = 256;
const BANDS = 20;

class VocoderProcessor extends AudioWorkletProcessor {
    constructor() {
        super();
        this.state = 'idle';
        this.pointer = 0;
        this.buffer = 0;
        this.internal = true;
        this.frequency = this.targetFrequency = 110;
        this.phase = 0;
        this.wave = 0;
        this.square = this.sine = 0;
        this.count = 0;
        this.settingsId = null;
        this.settleFrames = Math.round(0.35 * sampleRate);
        this.settingsFrames = 0;
        this.capture = null;
        this.squares = new Float64Array(3);
        this.peaks = new Float32Array(3);
        this.report = {
            type: 'meter', peak: this.peaks, rms: new Float32Array(3),
            envelopes: new Float32Array(BANDS), centers: new Float32Array(BANDS), voicing: -1, order: 0, activity: 0
        };
        this.interval = Math.round(sampleRate / 20);
        this.oscillatorStep = 1 - Math.exp(-1 / (0.015 * sampleRate));
        this.port.onmessage = ({data}) => {
            if (data.type === 'init' && this.state === 'idle') this.init(data.module);
            if (data.type === 'dispose') this.dispose();
            if (this.state !== 'ready') return;
            if (data.type === 'settings') this.settings(data);
            if (data.type === 'capture') {
                this.capture = {id:data.id, skip:this.settleFrames,
                    remaining:Math.round(3 * sampleRate), power:0};
            }
            if (data.type === 'cancel-capture') this.capture = null;
        };
    }

    async init(module) {
        this.state = 'loading';
        try {
            if (!(sampleRate >= 32000 && sampleRate <= 96000))
                throw new Error('Unsupported sample rate: '+sampleRate+' Hz (supported: 32–96 kHz)');
            let rejectInstantiation;
            const failure = new Promise((_, reject) => { rejectInstantiation = reject; });
            const loader = VocoderModule({
                instantiateWasm(imports, receive) {
                    WebAssembly.instantiate(module, imports)
                        .then(instance => receive(instance, module))
                        .catch(rejectInstantiation);
                    return {};
                }
            });
            const wasm = await Promise.race([loader, failure]);
            if (this.state !== 'loading') return;
            this.wasm = wasm;
            this.pointer = wasm._wasm_vocoder_create(sampleRate);
            if (!this.pointer) throw new Error('DSP initialization failed');
            this.buffer = wasm._malloc(3 * CAPACITY * Float32Array.BYTES_PER_ELEMENT);
            if (!this.buffer) throw new Error('Could not allocate DSP audio buffers');
            this.heap = wasm.HEAPF32;
            this.state = 'ready';
            this.port.postMessage({type: 'ready'});
        } catch (error) {
            if (this.state !== 'closed') {
                this.port.postMessage({type: 'error', message: error.message});
                this.dispose();
            }
        }
    }

    dispose() {
        if (this.pointer) this.wasm._wasm_vocoder_destroy(this.pointer);
        if (this.buffer) this.wasm._free(this.buffer);
        this.pointer = this.buffer = 0;
        this.state = 'closed';
    }

    settings(data) {
        const w = this.wasm;
        const p = this.pointer;
        for (let k = 0; k < data.controls.length; k++)
            w._wasm_vocoder_set_control(p, k, data.controls[k]);
        w._wasm_vocoder_set_attack_release(p, ...data.envelope);
        w._wasm_vocoder_set_wet_dry(p, data.wet, data.dry);
        w._wasm_vocoder_set_preemphasis(p, data.preemphasis);
        w._wasm_vocoder_set_sibilance(p, data.sibilance);
        this.internal = data.internal;
        if (Number.isFinite(data.frequency))
            this.targetFrequency = Math.min(880, Math.max(30, data.frequency));
        this.wave = data.wave;
        this.settingsId = data.id;
        this.settingsFrames = this.settleFrames;
    }

    oscillator() {
        this.frequency += this.oscillatorStep * (this.targetFrequency - this.frequency);
        this.square += this.oscillatorStep * ((this.wave === 1 ? 1 : 0) - this.square);
        this.sine += this.oscillatorStep * ((this.wave === 2 ? 1 : 0) - this.sine);
        const a = this.phase, b = 2*a - Math.floor(2*a), c = 3*a - Math.floor(3*a);
        const saw = 0.4*(2*a-1) + 0.3*(2*b-1) + 0.2*(2*c-1);
        const square = (a < 0.5 ? 0.55 : -0.55) + (c < 0.5 ? 0.18 : -0.18);
        const sine = this.sine > 1e-6 ? 0.6*Math.sin(2*Math.PI*a) + 0.25*Math.sin(2*Math.PI*b) : 0;
        this.phase += this.frequency / sampleRate;
        this.phase -= Math.floor(this.phase);
        return saw*(1-this.square-this.sine) + square*this.square + sine*this.sine;
    }

    meter(channel, value) {
        this.peaks[channel] = Math.max(this.peaks[channel], Math.abs(value));
        this.squares[channel] += value * value;
    }

    process(inputs, outputs) {
        if (this.state === 'closed') return false;
        const channels = outputs[0];
        if (this.state !== 'ready' || !channels?.[0]) return true;
        const frames = channels[0].length;
        const modulator = inputs[0]?.[0];
        const carrier = inputs[1]?.[0];
        const base = this.buffer / 4;
        const heap = this.heap;
        const capture = this.capture;
        for (let start = 0; start < frames; start += CAPACITY) {
            const length = Math.min(CAPACITY, frames - start);
            for (let i = 0; i < length; i++) {
                const m = modulator?.[start + i] ?? 0;
                const c = this.internal ? this.oscillator() : (carrier?.[start + i] ?? 0);
                heap[base + i] = Number.isFinite(m) ? m : 0;
                heap[base + CAPACITY + i] = Number.isFinite(c) ? c : 0;
                this.meter(0, heap[base + i]);
                this.meter(1, heap[base + CAPACITY + i]);
            }
            this.wasm._wasm_vocoder_process(this.pointer, this.buffer,
                this.buffer + CAPACITY*4, this.buffer + CAPACITY*8, length);
            for (let i = 0; i < length; i++) {
                const y = heap[base + 2*CAPACITY + i];
                for (let ch = 0; ch < channels.length; ch++) channels[ch][start + i] = y;
                this.meter(2, y);
                if (capture) {
                    if (capture.skip > 0) capture.skip--;
                    else if (capture.remaining > 0) {
                        capture.power += y * y;
                        capture.remaining--;
                    }
                }
            }
        }
        if (capture && capture.remaining === 0) {
            this.port.postMessage({type:'capture-result', id:capture.id,
                rms:Math.sqrt(capture.power / Math.round(3 * sampleRate))});
            this.capture = null;
        }
        if (this.settingsId != null) {
            this.settingsFrames -= frames;
            if (this.settingsFrames <= 0) {
                this.port.postMessage({type:'settings-settled', id:this.settingsId});
                this.settingsId = null;
            }
        }
        this.count += frames;
        if (this.count >= this.interval) {
            for (let k = 0; k < 3; k++) this.report.rms[k] = Math.sqrt(this.squares[k] / this.count);
            for (let k = 0; k < BANDS; k++)
                this.report.envelopes[k] = this.wasm._wasm_vocoder_get_env(this.pointer, k);
            const voicing = this.wasm._wasm_vocoder_get_voicing(this.pointer);
            if (voicing !== this.report.voicing) {
                const count = this.wasm._wasm_vocoder_get_nbands(this.pointer);
                this.report.centers.fill(0);
                for (let k = 0; k < count; k++)
                    this.report.centers[k] = this.wasm._wasm_vocoder_get_center(this.pointer, k);
                this.report.order = this.wasm._wasm_vocoder_get_order(this.pointer);
                this.report.voicing = voicing;
            }
            this.report.activity = this.wasm._wasm_vocoder_get_activity(this.pointer);
            this.port.postMessage(this.report);
            this.count = 0;
            this.squares.fill(0);
            this.peaks.fill(0);
        }
        return true;
    }
}

registerProcessor('vocoder-processor', VocoderProcessor);
