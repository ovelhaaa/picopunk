'use strict';

const $ = id => document.getElementById(id);
const value = id => Number($(id).value);
const db = amplitude => 20 * Math.log10(amplitude);
const linear = decibels => 10 ** (decibels / 20);
const bars = [];
const labels = [];
let displayedVoicing = -1;
for (let k = 0; k < 20; k++) {
    const bar = document.createElement('div');
    bar.className = 'env-bar';
    const inner = document.createElement('div');
    inner.className = 'env-bar-inner';
    bar.append(inner);
    $('env-container').append(bar);
    bars.push(inner);
    const label = document.createElement('span');
    labels.push(label);
    $('env-labels').append(label);
}

for (const [id, name, min, max, initial] of [
    ['mod-gain','Modulator Input Gain',-24,18,0],
    ['car-gain','Carrier Input Gain',-24,18,0],
    ['makeup','Makeup Gain',-24,18,0],
    ['output','Output Gain',-48,12,0],
    ['body','Body',-6,6,0], ['presence','Presence',-6,6,0], ['air','Air',-6,6,0]
]) {
    const label = document.createElement('label');
    const readout = document.createElement('span');
    readout.id = 'val-'+id;
    const range = document.createElement('input');
    Object.assign(range, {type:'range', id, min, max, step:0.01, value:initial});
    label.append(name+' ', readout, range);
    $('voicing').append(label);
}

for (const [id, name, section, min, max, initial] of [
    ['noise-amount','Noise amount','articulation',0,1,1],
    ['contrast','Spectral Contrast','spectral-dynamics',-1,1,0],
    ['dynamics','Envelope Dynamics','spectral-dynamics',-1,1,0]
]) {
    const label = document.createElement('label');
    const display = document.createElement('span');
    display.id = 'val-'+id;
    const input = document.createElement('input');
    Object.assign(input, {id,type:'range',min,max,step:0.01,value:initial});
    label.append(name+' ', display, input);
    $(section).append(label);
}

const fields = [
    'engine','voice-layout','detector','noise-mode','saturation','bypass','protection',
    'mod-gain','car-gain','makeup','output','body','presence','air','slider-attack',
    'slider-rel-low','slider-rel-high','slider-wet','slider-dry','slider-sibilance',
    'slider-preemph','noise-amount','contrast','dynamics','consonant','response','pre-filter'
];
const readSettings = () => Object.fromEntries(fields.map(id =>
    [id, $(id).type === 'checkbox' ? +$(id).checked : value(id)]));
const initialSettings = readSettings();
const builtIn = new Map();
const sliderDisplays = new Map();

function validateSettings(config) {
    if (!config || typeof config !== 'object' || Object.keys(config).length !== fields.length) return false;
    return fields.every(id => {
        const input = $(id), n = config[id];
        if (!Number.isFinite(n)) return false;
        if (input.type === 'checkbox') return n === 0 || n === 1;
        if (input.tagName === 'SELECT') return [...input.options].some(option => Number(option.value) === n);
        const min = Number(input.min), position = (n-min)/Number(input.step);
        return n >= min && n <= Number(input.max) && Math.abs(position-Math.round(position)) < 1e-8;
    });
}

function applySettings(config) {
    for (const id of fields) {
        if ($(id).type === 'checkbox') $(id).checked = Boolean(config[id]);
        else $(id).value = config[id];
        sliderDisplays.get(id)?.();
    }
}

let session = null;
let wave = 0;
let capture = null;
let captureId = 0;
let settingsRevision = 0;
let captureNotice = '';
const slots = [
    {settings:initialSettings, preset:'m1-reference'},
    {settings:{...initialSettings, 'voice-layout':1}, preset:''}
];
const levels = [null,null];
const slot = () => $('slot').selectedIndex;
const canvas = $('waveform-canvas');
const plot = canvas.getContext('2d');

function status(text, detail) {
    $('status-text').textContent = text;
    $('status-text').className = 'status '+(text === 'LIVE' ? 'on' : 'off');
    $('status-detail').textContent = detail;
}

function matchingGain() {
    if (!comparisonRoute() || !$('match').checked || levels.some(x => x === null)) return 1;
    return linear(Math.min(0, Math.min(...levels) - levels[slot()]));
}

function monitor(s) {
    const gain = matchingGain();
    // Hold attenuation until the worklet has rendered the engine transition.
    if (gain < s.matchTarget || (!s.settingsPending && !s.settingsFrame)) {
        s.match.gain.setTargetAtTime(gain, s.audio.currentTime, 0.02);
        s.matchTarget = gain;
    }
    s.monitor.gain.setTargetAtTime($('monitor').checked && s.ready ? 1 : 0, s.audio.currentTime, 0.015);
}

function sendSettings(s) {
    if (session !== s) return;
    s.settingsFrame = 0;
    s.settingsPending = true;
    s.settingsId++;
    s.node.port.postMessage({
        type:'settings', id:s.settingsId, source:$('carrier-source').value, wave,
        frequency:value('slider-carrier-freq'),
        controls:[value('engine'), value('detector'), +(value('noise-mode') === 1), value('saturation'),
            +$('bypass').checked, linear(value('mod-gain')), linear(value('car-gain')),
            linear(value('makeup')), linear(value('body'))-1, linear(value('presence'))-1,
            linear(value('air'))-1, +$('protection').checked,linear(value('output')), value('contrast'), value('dynamics'),
            +(value('noise-mode') === 2), value('noise-amount'), value('consonant'), value('pre-filter'),
            value('voice-layout'), value('response')],
        envelope:['attack','rel-low','rel-high'].map(id => value('slider-'+id)),
        wet:value('slider-wet'), dry:value('slider-dry'),
        preemphasis:value('slider-preemph'), sibilance:value('slider-sibilance')
    });
    monitor(s);
}

function settings(s) {
    if (!s?.ready || s.settingsFrame) return;
    s.settingsFrame = requestAnimationFrame(() => sendSettings(s));
}

const comparisonRoute = () => value('monitor-route') === 0 && $('carrier-source').value !== 'synth';

function canCapture(s) {
    return comparisonRoute() && s?.ready && s.sources[0]?.revision === s.sourceRevision[0] &&
        ($('carrier-source').value === 'osc' ||
         s.sources[1]?.revision === s.sourceRevision[1]);
}

function cancelCapture() {
    if (capture) session?.node?.port.postMessage({type:'cancel-capture'});
    capture = null;
    captureNotice = '';
}

function resetMeasurements(index) {
    if (index === undefined) levels.fill(null);
    else levels[index] = null;
    cancelCapture();
    showMatching();
}

function showMatching() {
    $('capture').disabled = !canCapture(session);
    $('matching').textContent = levels.map((x,i) =>
        (i ? 'B ' : 'A ') + (x === null ? 'unmeasured' : x.toFixed(1)+' dBFS')
    ).join(' · ') + (capture ? ' · measuring…' : captureNotice) +
        (comparisonRoute() ? '' : ' · Select Vocoder and a repeating carrier to measure.');
}

function finishCapture(data, s) {
    if (!capture || data.id !== capture.id || !canCapture(s)) return;
    if (data.rms >= 1e-5) levels[capture.slot] = db(data.rms);
    else {
        levels[capture.slot] = null;
        captureNotice = ' · Signal too quiet to measure';
    }
    capture = null;
    showMatching();
    monitor(s);
}

function meter(data) {
    const fmt = v => v > 0 ? db(v).toFixed(1) : '−∞';
    $('meter').textContent = ['Mod','Carrier','Output'].map((name,k) =>
        name+' '+fmt(data.peak[k])+' / '+fmt(data.rms[k])).join(' · ')+' dBFS';
    $('clip').textContent = data.peak[2] >= 1 ? 'Output reached full scale' : '';
    if (displayedVoicing !== data.voicing) {
        displayedVoicing = data.voicing;
        let count = 0;
        for (let k = 0; k < labels.length; k++) {
            const hz = data.centers[k];
            bars[k].parentNode.hidden = labels[k].hidden = !hz;
            labels[k].textContent = !hz ? '' : hz < 1000 ? Math.round(hz) : (hz/1000).toFixed(1)+'k';
            if (hz) count++;
        }
        $('layout-detail').textContent = ['Classic','Vintage','Precision'][data.voicing] +
            ' · '+count+' bands · Order '+data.order;
    }
    $('activity').value = data.activity;
    carrierUI.meter(data);
    for (let k = 0; k < bars.length; k++)
        bars[k].parentNode.style.height = Math.max(0, Math.min(100, (db(data.envelopes[k])+72)*100/72))+'%';
}

function draw(s) {
    if (session !== s || !s.ready) return;
    const ratio = window.devicePixelRatio || 1;
    const w = Math.round(canvas.clientWidth*ratio), h = Math.round(canvas.clientHeight*ratio);
    if (canvas.width !== w || canvas.height !== h) {
        canvas.width = w;
        canvas.height = h;
    }
    s.analyser.getFloatTimeDomainData(s.samples);
    plot.clearRect(0,0,w,h);
    plot.strokeStyle = '#69f0ae';
    plot.beginPath();
    for (let i = 0; i < s.samples.length; i++) {
        const x = i*w/(s.samples.length-1);
        const y = h*(0.5-0.5*s.samples[i]);
        if (i) plot.lineTo(x,y);
        else plot.moveTo(x,y);
    }
    plot.stroke();
    s.frame = requestAnimationFrame(() => draw(s));
}

function testBuffer(audio, type) {
    const length = 2 * audio.sampleRate;
    const buffer = audio.createBuffer(1, length, audio.sampleRate);
    const samples = buffer.getChannelData(0);
    let seed = 0x12345678;
    for (let i = 0; i < length; i++) {
        const t = i / audio.sampleRate;
        const sin = f => Math.sin(2*Math.PI*f*t);
        seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5;
        const white = (seed >>> 0)/2147483648 - 1;
        if (type === 'noise') samples[i] = 0.25*white;
        else if (type === 'tones') samples[i] = 0.2*(sin(180)+sin(720)+sin(2400));
        else {
            const syllable = t % 0.5;
            const envelope = Math.sin(Math.PI*syllable/0.5)**2;
            samples[i] = envelope*(syllable < 0.34 ?
                0.24*sin(120)+0.13*sin(720)+0.10*sin(1320)+0.06*sin(2520) :
                0.25*white*sin(4900));
        }
    }
    return buffer;
}

function release(source) {
    if (!source) return;
    source.node.disconnect();
    if (source.stream) source.stream.getTracks().forEach(track => track.stop());
    else source.node.stop();
}

function sourceStatus(s) {
    const detail = s.sourceErrors.filter(Boolean).join(' · ');
    const rate = s.audio.sampleRate+' Hz' + (s.fallbackRate ?
        ' (fallback from '+s.fallbackRate+' Hz)' : '');
    status('LIVE', detail ? detail+' · '+rate : rate+' · WASM · AudioWorklet');
    showMatching();
}

async function source(s, channel) {
    const revision = ++s.sourceRevision[channel];
    release(s.sources[channel]);
    s.sources[channel] = null;
    s.sourceErrors[channel] = null;
    sourceStatus(s);
    const type = $(channel ? 'carrier-source' : 'modulator').value;
    if (type === 'osc' || type === 'synth') return;
    let stream;
    let buffer;
    const current = () => session === s && revision === s.sourceRevision[channel];
    try {
        if (type === 'mic' || type === 'external') {
            $('monitor').checked = false;
            s.monitor.gain.cancelScheduledValues(s.audio.currentTime);
            s.monitor.gain.setValueAtTime(0,s.audio.currentTime);
            const deviceId = channel && $('device').value;
            stream = await navigator.mediaDevices.getUserMedia({audio:{
                echoCancellation:false, noiseSuppression:false, autoGainControl:false,
                ...(deviceId ? {deviceId:{exact:deviceId}} : {})
            }});
            if (!current()) {
                stream.getTracks().forEach(track => track.stop());
                return;
            }
            const deviceList = $('device');
            const selected = deviceList.value;
            navigator.mediaDevices.enumerateDevices().then(devices => {
                if (!current()) return;
                deviceList.length = 1;
                for (const device of devices.filter(d => d.kind === 'audioinput' && d.deviceId))
                    deviceList.add(new Option(device.label || 'Audio input',device.deviceId));
                if ([...deviceList.options].some(option => option.value === selected)) deviceList.value = selected;
            }).catch(() => {});
        } else if (type === 'file') {
            const file = $(channel ? 'car-file' : 'mod-file').files[0];
            if (!file) throw new Error('Choose a local '+(channel ? 'carrier' : 'modulator')+' file');
            buffer = await s.audio.decodeAudioData(await file.arrayBuffer());
        } else buffer = testBuffer(s.audio,type);
        if (!current()) return;
        const node = stream ? s.audio.createMediaStreamSource(stream) : s.audio.createBufferSource();
        node.connect(s.node,0,channel);
        if (buffer) {
            node.buffer = buffer;
            node.loop = true;
            node.start();
        }
        s.sources[channel] = {node,stream,revision};
        sourceStatus(s);
    } catch (error) {
        stream?.getTracks().forEach(track => track.stop());
        if (current()) {
            s.sourceErrors[channel] = error.message;
            sourceStatus(s);
        }
    }
}

function stop(error) {
    const s = session;
    session = null;
    carrierUI.cancelInputs();
    if (s) {
        s.abort.abort();
        clearTimeout(s.timeout);
        cancelAnimationFrame(s.frame);
        cancelAnimationFrame(s.settingsFrame);
        s.node?.port.postMessage({type:'dispose'});
        s.node?.disconnect();
        s.sources.forEach(release);
        s.audio.close().catch(() => {});
    }
    $('monitor').checked = false;
    $('btn-power').classList.remove('active');
    bars.forEach(bar => { bar.parentNode.style.height = '0'; });
    plot.clearRect(0,0,canvas.width,canvas.height);
    resetMeasurements();
    $('meter').textContent = 'Peak / RMS (dBFS)';
    $('clip').textContent = '';
    $('activity').value = 0;
    $('synth-meter').textContent = '';
    $('synth-envelope').value = 0;
    $('midi-activity').textContent = '';
    status(error ? 'ERROR' : 'OFFLINE', error || 'Click power to start audio engine');
}

const supportedRate = rate => rate >= 32000 && rate <= 96000;

async function start() {
    let s;
    try {
        s = {audio:new AudioContext(), abort:new AbortController(), sourceRevision:[0,0],
            sources:[null,null], sourceErrors:[null,null], settingsId:0, matchTarget:1};
        session = s;
        $('btn-power').classList.add('active');
        status('STARTING…','Loading WASM and AudioWorklet');
        s.timeout = setTimeout(() => { if (session === s) stop('Audio engine startup timed out'); },12000);
        if (!supportedRate(s.audio.sampleRate)) {
            s.fallbackRate = s.audio.sampleRate;
            await s.audio.close();
            if (session !== s) return;
            try {
                s.audio = new AudioContext({sampleRate:48000});
            } catch {
                throw new Error('Unsupported sample rate: '+s.fallbackRate+' Hz. 48000 Hz fallback unavailable.');
            }
        }
        if (!supportedRate(s.audio.sampleRate))
            throw new Error('Unsupported sample rate: '+s.audio.sampleRate+' Hz (supported: 32–96 kHz)');
        await s.audio.resume();
        if (session !== s) return;
        const checkedFetch = async url => {
            const response = await fetch(url,{signal:s.abort.signal});
            if (!response.ok) throw new Error(url+' returned HTTP '+response.status);
            return response;
        };
        const [module, glue, processor] = await Promise.all([
            checkedFetch('vocoder.wasm').then(response => response.arrayBuffer()).then(WebAssembly.compile),
            checkedFetch('vocoder.js').then(response => response.text()),
            checkedFetch('vocoder_processor.js').then(response => response.text())
        ]);
        if (session !== s) return;
        const url = URL.createObjectURL(new Blob([glue,'\n;\n',processor],{type:'application/javascript'}));
        try { await s.audio.audioWorklet.addModule(url); }
        finally { URL.revokeObjectURL(url); }
        if (session !== s) return;
        s.node = new AudioWorkletNode(s.audio,'vocoder-processor',{
            numberOfInputs:2, numberOfOutputs:1, outputChannelCount:[1],
            channelCount:1, channelCountMode:'explicit'
        });
        s.analyser = s.audio.createAnalyser();
        s.samples = new Float32Array(s.analyser.fftSize);
        s.match = s.audio.createGain();
        s.monitor = s.audio.createGain();
        s.monitor.gain.value = 0;
        s.node.connect(s.analyser).connect(s.match).connect(s.monitor).connect(s.audio.destination);
        s.node.onprocessorerror = () => { if (session === s) stop('AudioWorklet processing failed'); };
        s.node.port.onmessage = ({data}) => {
            if (session !== s) return;
            if (data.type === 'error') stop(data.message);
            if (data.type === 'meter') meter(data);
            if (data.type === 'carrier-captured') carrierUI.captured(data);
            if (data.type === 'capture-result') finishCapture(data,s);
            if (data.type === 'settings-settled' && data.id === s.settingsId) {
                s.settingsPending = false;
                monitor(s);
            }
            if (data.type === 'ready') {
                clearTimeout(s.timeout);
                s.ready = true;
                sourceStatus(s);
                carrierUI.sync(s);
                s.node.port.postMessage({type:'route',route:value('monitor-route')});
                sendSettings(s);
                source(s,0);
                source(s,1);
                draw(s);
            }
        };
        s.node.port.postMessage({type:'init',module});
    } catch (error) {
        if (!s || session === s) stop(error.message);
    }
}

$('btn-power').onclick = () => session ? stop() : start();
$('monitor').onchange = () => { if (session?.ready) monitor(session); };
$('match').onchange = () => { if (session?.ready) monitor(session); };
$('monitor-route').onchange = () => {
    cancelCapture();
    showMatching();
    if (session?.ready) {
        session.node.port.postMessage({type:'route',route:value('monitor-route')});
        monitor(session);
    }
};
function showPreset() {
    const active = slots[slot()];
    const preset = builtIn.get(active.preset);
    $('preset').value = preset ? preset.id : '';
    const modified = preset && fields.some(id => preset.settings[id] !== active.settings[id]);
    $('preset-status').textContent = modified ? 'Modified' : '';
    $('preset-description').textContent = preset ?
        [preset.description, preset.modulator, preset.carrier, preset.nominalGain, preset.listen].join(' ') : '';
}

function edited() {
    ++settingsRevision;
    slots[slot()].settings = readSettings();
    resetMeasurements(slot());
    showPreset();
    settings(session);
}

$('slot').onchange = () => {
    ++settingsRevision;
    cancelCapture();
    applySettings(slots[slot()].settings);
    showPreset();
    showMatching();
    settings(session);
};
$('preset').onchange = () => {
    const preset = builtIn.get($('preset').value);
    if (!preset) return;
    slots[slot()].preset = preset.id;
    applySettings(preset.settings);
    edited();
};
$('preset-reset').onclick = () => {
    const preset = builtIn.get(slots[slot()].preset) || builtIn.get('m1-reference');
    slots[slot()].preset = preset?.id || '';
    applySettings(preset?.settings || initialSettings);
    edited();
};
function exportPreset(preset, filename) {
    const content = JSON.stringify(preset, null, 2);
    const url = URL.createObjectURL(new Blob([content],{type:'application/json'}));
    const link = document.createElement('a');
    link.href = url;
    link.download = filename;
    link.click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
}
$('preset-export').onclick = () =>
    exportPreset({version:1, settings:readSettings()},'picopunk-preset.json');
$('performance-export').onclick = () => {
    const parameters = carrierUI.parameters();
    if (!carrierUI.validParameters(parameters)) return;
    exportPreset({kind:'picopunk-performance',version:1,synth:{parameters},
        vocoder:{version:1,settings:readSettings()},performance:carrierUI.settings()},'picopunk-performance.json');
};

function selectSynthSource() {
    if ($('carrier-source').value !== 'synth') {
        $('carrier-source').value = 'synth';
        $('carrier-source').onchange();
    }
}

function applyPerformancePreset(preset, selected) {
    if (preset?.version !== 1 || Object.keys(preset).length !== 5 ||
        !preset.synth || Object.keys(preset.synth).length !== 1 ||
        !carrierUI.validParameters(preset.synth.parameters) ||
        preset.vocoder?.version !== 1 || Object.keys(preset.vocoder).length !== 2 ||
        !validateSettings(preset.vocoder.settings) ||
        !carrierUI.validPerformance(preset.performance)) throw new Error('Invalid PicoPunk performance preset');
    selectSynthSource();
    carrierUI.applyParameters(preset.synth.parameters);
    carrierUI.applyPerformance(preset.performance);
    slots[selected].preset = '';
    applySettings(preset.vocoder.settings);
    edited();
}

$('preset-import').onchange = async () => {
    const file = $('preset-import').files[0];
    if (!file) return;
    const selected = slot();
    const revision = ++settingsRevision;
    $('preset-import').value = '';
    const current = () => slot() === selected && settingsRevision === revision;
    try {
        if (file.size > 32768) throw new Error('Preset file exceeds 32 KiB');
        const content = await file.text();
        if (!current()) return;
        const preset = JSON.parse(content);
        if (preset?.kind === 'picopunk-performance') {
            await carrierUI.ready;
            if (!current()) return;
            applyPerformancePreset(preset,selected);
        } else {
            if (preset?.version !== 1 || !validateSettings(preset.settings)) throw new Error('Invalid PicoPunk preset');
            slots[selected].preset = '';
            applySettings(preset.settings);
            edited();
        }
        $('preset-status').textContent = 'Imported';
    } catch (error) {
        if (current()) $('preset-status').textContent = error.message;
    }
};
const vocoderPresetsReady = fetch('presets.json').then(response => {
    if (!response.ok) throw new Error('Could not load factory presets');
    return response.json();
}).then(library => {
    if (library.version !== 1 || !Array.isArray(library.presets) ||
        !library.presets.every(preset => validateSettings(preset.settings)))
        throw new Error('Invalid factory presets');
    for (const preset of library.presets) {
        builtIn.set(preset.id,preset);
        $('preset').add(new Option(preset.name,preset.id));
    }
    showPreset();
}).catch(error => { $('preset-status').textContent = error.message; });

$('capture').onclick = () => {
    const s = session;
    if (!canCapture(s)) return;
    if (s.settingsFrame) {
        cancelAnimationFrame(s.settingsFrame);
        sendSettings(s);
    }
    captureNotice = '';
    capture = {slot:slot(), id:++captureId};
    s.node.port.postMessage({type:'capture', id:capture.id});
    showMatching();
};
for (const [id,channel] of [['modulator',0],['mod-file',0],['carrier-source',1],['car-file',1],['device',1]]) {
    $(id).onchange = () => {
        if (id === 'carrier-source') {
            ++settingsRevision;
            const selected = $('carrier-source').value;
            $('reference-carrier').hidden = selected !== 'osc';
            if (selected !== 'synth') carrierUI.releaseAll();
            else if (session?.ready) carrierUI.sync(session);
        }
        resetMeasurements();
        if (session?.ready) source(session,channel);
        settings(session);
    };
}
$('devices').onclick = async () => {
    try {
        const select = $('device');
        const devices = await navigator.mediaDevices.enumerateDevices();
        select.length = 1;
        for (const device of devices.filter(d => d.kind === 'audioinput' && d.deviceId))
            select.add(new Option(device.label || 'Audio input',device.deviceId));
    } catch (error) {
        $('status-detail').textContent = error.message;
    }
};
document.querySelectorAll('.carrier-btn').forEach((button,index) => {
    button.onclick = () => {
        document.querySelector('.carrier-btn.active')?.classList.remove('active');
        button.classList.add('active');
        wave = index;
        resetMeasurements();
        settings(session);
    };
});
for (const range of document.querySelectorAll('input[type=range]:not(#synth-bend)')) {
    const key = range.id.replace('slider-','');
    const readout = $('val-'+key);
    const units = ['mod-gain','car-gain','makeup','output','body','presence','air'].includes(key) ?
        ' dB' : ({attack:' ms','rel-low':' ms','rel-high':' ms','carrier-freq':' Hz'}[key] || '');
    const refresh = () => { readout.textContent = Number(range.value).toFixed(units === ' Hz' ? 0 : 2)+units; };
    refresh();
    sliderDisplays.set(range.id,refresh);
    range.oninput = () => {
        refresh();
        if (range.id === 'slider-carrier-freq') { resetMeasurements(); settings(session); }
        else edited();
    };
}
for (const id of fields) if ($(id).type !== 'range') $(id).onchange = edited;
const carrierUI = createCarrierUI({
    getSession:() => session,
    changed:() => { ++settingsRevision; }
});
$('performance-preset').onchange = async () => {
    const control = $('performance-preset');
    const id = control.value;
    if (!id) return;
    control.value = '';
    const revision = ++settingsRevision;
    const [loaded] = await Promise.all([carrierUI.ready,vocoderPresetsReady]);
    if (settingsRevision !== revision || !loaded) return;
    const [synth,vocoder,mode,chord,memory] = {
        robot:['analog-robot','robot-1978',0,0,[0]],
        choir:['velvet-choir','velvet-choir',1,4,[0]],
        precision:['precision-carrier','french-robot',2,0,[0,4,7,11]]
    }[id];
    const preset = builtIn.get(vocoder);
    if (!preset) {
        $('preset-status').textContent = 'Performance preset requires the vocoder preset '+vocoder;
        return;
    }
    selectSynthSource();
    carrierUI.preset(synth);
    carrierUI.applyPerformance({mode,chord,inversion:0,key:0,scale:0,
        memory:[...memory,...Array(8-memory.length).fill(-1)]});
    slots[slot()].preset = preset.id;
    applySettings(preset.settings);
    edited();
    $('preset-status').textContent = 'Performance preset applied';
};
showMatching();
