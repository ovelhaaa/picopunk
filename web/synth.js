'use strict';

// Port messages carry controller events. The worklet runs the shared C sequencer and synth.
const carrierEvent = Object.freeze({
    on:0, off:1, pedal:2, bend:3, notesOff:4, soundOff:5, parameter:7, preset:8,
    mode:9, chord:10, inversion:11, scale:12, key:13, capture:14, interval:15
});

function createCarrierUI({getSession, changed}) {
    const element = id => document.getElementById(id);
    const virtualChannel = 16;
    const waves = ['Saw','Pulse','Triangle','Sine','Noise'];
    const oscillator = [['Waveform',waves],['Level',.01],['Octave',1],
        ['Semitone',1],['Fine (cents)',1],['Pulse width',.01]];
    const groups = [
        ['Oscillator 1',oscillator], ['Oscillator 2',oscillator],
        ['ADSR',[['Attack (ms)',1],['Decay (ms)',1],['Sustain level',.01],['Release (ms)',1],
            ['Velocity amount',.01],['Bend range (semitones)',1]]],
        ['Voice and mix',[['Detune (cents)',1],['Brightness',.01],['Noise mix',.01],
            ['Polyphony',[1,2,4,6,8]],['Unison',['Dual','Ensemble','Supersaw']],
            ['Phase',['Deterministic Spread','Reset','Free Running']],['Carrier gain',.01],
            ['Noise tone',.01],['Gain staging',['Fixed Headroom','Voice-count Compensation','Smooth Energy Compensation']]]]
    ];
    const performance = [
        ['mode','play-mode'], ['chord','chord-type'], ['inversion','chord-inversion'],
        ['scale','chord-scale'], ['key','chord-key']
    ];
    const names = ['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'];
    const computer = ['KeyA','KeyW','KeyS','KeyE','KeyD','KeyF','KeyT','KeyG','KeyY','KeyH','KeyU','KeyJ','KeyK'];
    const glyphs = 'AWSEDFTGYHUJK';
    const keys = [];
    const held = new Map();
    const counts = new Uint8Array(128);
    const fields = [];
    const presets = new Map();
    const synthSelected = () => element('carrier-source').value === 'synth';
    let ranges, midi, midiPort, midiId = '', capturing = false, captureId = 0, dropped = 0;
    let memory = [0,-1,-1,-1,-1,-1,-1,-1];

    const send = (type, data = {}, s = getSession()) => {
        if (s?.ready) s.node.port.postMessage({type, ...data});
    };
    const batch = (events, s) => send('carrier-events', {events}, s);
    const event = (type, value = 0, key = 0, channel = virtualChannel) =>
        [carrierEvent[type],channel,key,value];
    const play = (type, value, key, channel) => {
        if (synthSelected()) batch([event(type,value,key,channel)]);
    };
    const noteName = note => names[note % 12] + (Math.floor(note / 12) - 1);
    const octave = () => Number(element('keyboard-octave').value);
    const parameters = () => fields.map(input => Number(input.value));
    const settings = () => ({
        ...Object.fromEntries(performance.map(([key,id]) => [key,element(id).selectedIndex])), memory:[...memory]
    });
    const performanceEvents = () => [
        ...performance.map(([key,id]) => event(key,element(id).selectedIndex)),
        ...memory.map((interval,index) => event('interval',interval,index))
    ];
    const sync = s => batch([
        ...parameters().map((value,i) => event('parameter',value,i)), ...performanceEvents(),
        event('pedal',+element('synth-pedal').checked), event('bend',Number(element('synth-bend').value))
    ],s);
    const updateKeys = () => keys.forEach((key,index) => {
        const note = octave()+index;
        key.textContent = noteName(note)+' '+glyphs[index];
        key.setAttribute('aria-pressed',String(Boolean(counts[note])));
    });
    const updateMemory = () => {
        element('chord-memory').textContent = memory.filter(i => i >= 0).map(i => '+'+i).join(' · ');
    };

    function press(id, index) {
        if (document.hidden || held.has(id) || !synthSelected() || !getSession()?.ready) return;
        const note = octave()+index;
        held.set(id,note);
        if (++counts[note] === 1) play('on',100,note);
        updateKeys();
    }

    function release(id) {
        if (!held.has(id)) return;
        const note = held.get(id);
        held.delete(id);
        if (--counts[note] === 0) play('off',0,note);
        updateKeys();
    }

    function clearKeyboard() {
        held.clear();
        counts.fill(0);
        updateKeys();
        element('synth-pedal').checked = false;
    }

    function cancelInputs() {
        clearKeyboard();
        element('synth-bend').value = 0;
        capturing = false;
        ++captureId;
        element('chord-capture').textContent = 'Capture chord';
    }

    function panic() {
        cancelInputs();
        send('panic');
        sync();
    }

    function releaseAll() {
        cancelInputs();
        batch([
            ...Array.from({length:17}, (_,c) => event('pedal',0,0,c)),
            event('notesOff',0,0,17), event('capture',-1), event('bend',0)
        ]);
    }

    for (let i = 0; i < computer.length; ++i) {
        const button = document.createElement('button');
        button.type = 'button';
        if ([1,3,6,8,10].includes(i)) button.className = 'accidental';
        button.onpointerdown = e => {
            if (e.button !== 0) return;
            button.setPointerCapture(e.pointerId);
            press('pointer'+e.pointerId,i);
        };
        button.onpointerup = button.onpointercancel = button.onlostpointercapture = e =>
            release('pointer'+e.pointerId);
        button.onkeydown = e => {
            if (e.code !== 'Space' && e.code !== 'Enter') return;
            e.preventDefault();
            press(e.code,i);
        };
        element('keyboard').append(button);
        keys.push(button);
    }
    updateKeys();
    updateMemory();
    names.forEach(name => element('chord-key').add(new Option(name)));
    for (let i = 0; i < 16; ++i) element('midi-channel').add(new Option(String(i+1),String(i)));
    window.addEventListener('keydown', e => {
        if (e.repeat || e.altKey || e.ctrlKey || e.metaKey ||
            e.target.closest?.('input,select,textarea,[contenteditable]')) return;
        const index = computer.indexOf(e.code);
        if (index >= 0 && synthSelected() && getSession()?.ready) {
            e.preventDefault();
            press(e.code,index);
        }
    });
    window.addEventListener('keyup', e => release(e.code));
    window.addEventListener('blur',panic);
    document.addEventListener('visibilitychange', () => { if (document.hidden) panic(); });
    element('keyboard-octave').onchange = updateKeys;
    element('synth-panic').onclick = panic;
    element('drone-stop').onclick = releaseAll;
    element('synth-pedal').onchange = () => play('pedal',+element('synth-pedal').checked);
    element('synth-bend').oninput = () => play('bend',Number(element('synth-bend').value));
    element('synth-center').onclick = () => {
        element('synth-bend').value = 0;
        play('bend',0);
    };
    for (const [key,id] of performance) element(id).onchange = () => {
        if (key === 'mode') clearKeyboard();
        batch([event(key,element(id).selectedIndex)]);
        changed();
    };
    element('chord-capture').onclick = () => {
        if (!synthSelected() || !getSession()?.ready) {
            element('chord-memory').textContent = 'Start audio and select Polyphonic synth to capture.';
            return;
        }
        capturing = !capturing;
        if (capturing) batch([event('capture',1)]);
        else send('carrier-capture',{id:++captureId});
        element('chord-capture').textContent = capturing ? 'Save captured chord' : 'Capture chord';
    };

    function midiMessage(port, data) {
        if (document.hidden || !data || data.length < 3 || port !== midiPort ||
            !getSession()?.ready || !synthSelected()) return;
        const channel = data[0] & 15;
        const selected = Number(element('midi-channel').value);
        if (selected >= 0 && selected !== channel) return;
        const message = data[0] & 0xf0;
        const a = data[1], b = data[2];
        if (message === 0x90) play(b ? 'on' : 'off',b,a,channel);
        else if (message === 0x80) play('off',0,a,channel);
        else if (message === 0xe0) {
            const bend = (a | (b << 7)) - 8192;
            play('bend',bend/(bend < 0 ? 8192 : 8191),0,channel);
        } else if (message === 0xb0 && a === 64) play('pedal',+(b >= 64),0,channel);
        else if (message === 0xb0 && a === 120) play('soundOff',0,0,channel);
        else if (message === 0xb0 && a === 123) play('notesOff',0,0,channel);
        else return;
        element('midi-activity').textContent =
            'Ch '+(channel+1)+' · '+message.toString(16).toUpperCase()+' · '+a+' / '+b;
    }

    function bindMidi() {
        const candidate = midi.inputs.get(midiId);
        const next = candidate?.state === 'connected' ? candidate : null;
        if (midiPort !== next) {
            if (midiPort) {
                midiPort.onmidimessage = null;
                // Clear stale notes from every hardware channel on disconnect or input change.
                batch(Array.from({length:16}, (_,c) => event('soundOff',0,0,c)));
            }
            midiPort = next;
            if (next) next.onmidimessage = e => midiMessage(next,e.data);
        }
        element('midi-status').textContent = next ? 'Connected · '+(next.name || 'MIDI input') :
            midiId ? 'Selected MIDI input disconnected' : 'Choose a MIDI input';
    }

    function listMidi() {
        const select = element('midi-device');
        select.length = 1;
        for (const port of midi.inputs.values())
            if (port.state === 'connected') select.add(new Option(port.name || 'MIDI input',port.id));
        if (midiId && ![...select.options].some(option => option.value === midiId))
            select.add(new Option('Disconnected MIDI input',midiId));
        select.value = midiId;
        bindMidi();
    }

    element('midi-connect').onclick = async () => {
        const button = element('midi-connect');
        if (!navigator.requestMIDIAccess) {
            element('midi-status').textContent = 'Web MIDI unavailable. Use the virtual keyboard.';
            return;
        }
        button.disabled = true;
        try {
            midi = await navigator.requestMIDIAccess({sysex:false});
            midi.onstatechange = listMidi;
            listMidi();
        } catch (error) {
            element('midi-status').textContent = 'MIDI access failed · '+error.message;
            button.disabled = false;
        }
    };
    element('midi-device').onchange = () => {
        midiId = element('midi-device').value;
        if (midi) bindMidi();
    };
    element('midi-channel').onchange = () =>
        batch(Array.from({length:16}, (_,c) => event('soundOff',0,0,c)));

    function validParameters(values) {
        return ranges && Array.isArray(values) && values.length === ranges.length &&
            ranges.every(([min,max,integer],i) => Number.isFinite(values[i]) &&
                values[i] >= min && values[i] <= max && (!integer || Number.isInteger(values[i])) &&
                (i !== 21 || [1,2,4,6,8].includes(values[i])));
    }

    function validPerformance(config) {
        if (!config || Object.keys(config).length !== performance.length+1 ||
            !performance.every(([key,id]) => Number.isInteger(config[key]) &&
                config[key] >= 0 && config[key] < element(id).length)) return false;
        const intervals = config.memory;
        return Array.isArray(intervals) && intervals.length === 8 && intervals[0] === 0 &&
            intervals.every((v,i) => Number.isInteger(v) && v >= -1 && v <= 127 &&
                (i === 0 || v === -1 || (intervals[i-1] >= 0 && v > intervals[i-1])));
    }

    function showParameters(values) {
        values.forEach((value,i) => {
            fields[i].value = value;
            fields[i].dataset.last = value;
        });
    }

    function applyParameters(values) {
        showParameters(values);
        batch(values.map((value,i) => event('parameter',value,i)));
    }

    function preset(id, notify = true) {
        const p = presets.get(id);
        if (!p) return false;
        element('synth-preset').value = id;
        const unison = p.parameters[22], polyphony = Math.min(p.parameters[21],[8,6,4][unison]);
        const oscillators = +(p.parameters[1] > 0)*(1+unison) + +(p.parameters[7] > 0);
        element('synth-preset-description').textContent = [
            p.description, p.use, p.voicings+'.',
            polyphony+' voices · '+oscillators+' osc/voice · gain '+p.parameters[24]
        ].join(' ');
        showParameters(p.parameters);
        batch([event('preset',0,p.index)]);
        if (notify) changed();
        return true;
    }

    function applyPerformance(config) {
        releaseAll();
        for (const [key,id] of performance) element(id).selectedIndex = config[key];
        memory = [...config.memory];
        updateMemory();
        batch(performanceEvents());
    }

    element('synth-preset').onchange = () => preset(element('synth-preset').value);
    element('synth-reset').onclick = () => preset('analog-robot');
    const ready = fetch('carrier-presets.json').then(response => {
        if (!response.ok) throw new Error('Could not load carrier presets');
        return response.json();
    }).then(library => {
        const expected = groups.reduce((sum,[,items]) => sum+items.length,0);
        ranges = library.ranges;
        if (library.version !== 1 || !Array.isArray(ranges) || ranges.length !== expected ||
            !Array.isArray(library.presets) || library.presets.length !== 12 ||
            new Set(library.presets.map(p => p.id)).size !== 12 ||
            !library.presets.every(p => validParameters(p.parameters))) throw new Error('Invalid carrier presets');
        for (const [title,items] of groups) {
            const group = document.createElement('fieldset');
            const legend = document.createElement('legend');
            legend.textContent = title;
            group.append(legend);
            for (const [name,options] of items) {
                const index = fields.length;
                const choices = Array.isArray(options);
                const input = document.createElement(choices ? 'select' : 'input');
                if (choices) options.forEach((label,i) =>
                    input.add(new Option(label,typeof label === 'number' ? label : i)));
                else {
                    const [min,max] = ranges[index];
                    Object.assign(input,{type:'number',min,max,step:options});
                }
                const label = document.createElement('label');
                label.append(name+' ',input);
                group.append(label);
                fields.push(input);
                input.onchange = () => {
                    const value = Number(input.value);
                    if (!input.value || !validParameters(parameters())) {
                        input.value = input.dataset.last;
                        return;
                    }
                    input.dataset.last = value;
                    element('synth-preset').value = '';
                    element('synth-preset-description').textContent = '';
                    batch([event('parameter',value,index)]);
                    changed();
                };
            }
            element('synth-controls').append(group);
        }
        for (const [index,p] of library.presets.entries()) {
            p.index = index;
            presets.set(p.id,p);
            element('synth-preset').add(new Option(p.name,p.id));
        }
        preset('analog-robot',false);
        return true;
    }).catch(error => {
        ranges = null;
        element('synth-preset-description').textContent = error.message;
        return false;
    });

    return {
        ready, preset, parameters, settings, validParameters, validPerformance, applyPerformance, panic,
        releaseAll, cancelInputs,
        applyParameters(values) {
            element('synth-preset').value = '';
            element('synth-preset-description').textContent = '';
            applyParameters(values);
        },
        sync(s) {
            dropped = 0;
            sync(s);
        },
        captured(data) {
            if (data.id !== captureId || !data.intervals) return;
            memory = data.intervals;
            updateMemory();
            changed();
        },
        meter(data) {
            const [voices,osc,pending,limit,env] = data.synth;
            if (data.dropped !== dropped) {
                dropped = data.dropped;
                panic();
            }
            element('synth-meter').textContent = voices+'/'+limit+' voices · '+osc+' oscillators' +
                (pending ? ' · '+pending+' pending' : '') + (dropped ? ' · '+dropped+' dropped events' : '');
            element('synth-envelope').value = env;
        }
    };
}
