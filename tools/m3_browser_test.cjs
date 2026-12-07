const assert = require('node:assert/strict');
const http = require('node:http');
const {readFileSync} = require('node:fs');
const {resolve} = require('node:path');
const {chromium} = require(resolve('build/browser/node_modules/playwright-core'));

const types = {
    '/':'text/html', '/lab.js':'text/javascript', '/synth.js':'text/javascript',
    '/vocoder_processor.js':'text/javascript', '/vocoder.js':'text/javascript',
    '/vocoder.wasm':'application/wasm', '/carrier-presets.json':'application/json',
    '/presets.json':'application/json'
};
const server = http.createServer((request,response) => {
    if (!Object.hasOwn(types,request.url)) return response.writeHead(404).end();
    response.writeHead(200,{'content-type':types[request.url],
        'content-security-policy':"style-src 'self' 'unsafe-inline'; font-src 'self'"});
    response.end(readFileSync('web'+(request.url === '/' ? '/index.html' : request.url)));
});

const midi = (page,...data) => page.evaluate(bytes => {
    window.testPort.onmidimessage?.({data:new Uint8Array(bytes)});
},data);
async function voices(page, count) {
    try {
        await page.waitForFunction(n =>
            document.querySelector('#synth-meter').textContent.startsWith(n+'/'),count,{timeout:12000});
    } catch (error) {
        const status = await page.locator('#status-detail').textContent();
        const meter = await page.locator('#synth-meter').textContent();
        const audio = await page.evaluate(() => session && {
            state:session.audio.state,time:session.audio.currentTime,node:Boolean(session.node)
        });
        throw new Error(`Expected ${count} voices, observed "${meter}" (${status}, ${JSON.stringify(audio)})`,{cause:error});
    }
}
// Wait for a meter update after actual audio time has elapsed, not stale DOM text.
async function freshVoices(page, count, seconds = .25) {
    await page.evaluate(({count,seconds}) => new Promise((resolve,reject) => {
        const meter = document.querySelector('#synth-meter');
        const until = session.audio.currentTime + seconds;
        const observer = new MutationObserver(() => {
            if (session.audio.currentTime < until) return;
            observer.disconnect();
            clearTimeout(timeout);
            if (meter.textContent.startsWith(count+'/')) resolve();
            else reject(new Error('Expected '+count+' voices, observed '+meter.textContent));
        });
        const timeout = setTimeout(() => { observer.disconnect(); reject(new Error('No fresh audio telemetry')); },12000);
        observer.observe(meter,{childList:true,characterData:true,subtree:true});
    }),{count,seconds});
}
const file = (page,preset) => page.locator('#preset-import').setInputFiles({
    name:'test-preset.json',mimeType:'application/json',buffer:Buffer.from(JSON.stringify(preset))
});

(async () => {
    await new Promise(resolve => server.listen(0,'127.0.0.1',resolve));
    const origin = 'http://127.0.0.1:'+server.address().port;
    const browser = await chromium.launch({args:['--autoplay-policy=no-user-gesture-required'],
        ...(process.argv[2] ? {executablePath:process.argv[2]} : {channel:'chrome'})});
    try {
        const page = await browser.newPage({viewport:{width:390,height:850}});
        const errors = [];
        page.on('pageerror',e => errors.push(e));
        await page.addInitScript(() => {
            const port = window.testPort = {id:'local-test-midi',name:'Test Keys',state:'connected'};
            const access = window.testMIDI = {inputs:new Map([[port.id,port]])};
            let calls = 0;
            Object.defineProperty(navigator,'requestMIDIAccess',{value: async () => {
                if (++calls === 1) throw new Error('test permission denied');
                return access;
            }});
            navigator.mediaDevices.getUserMedia = async () => {
                throw new DOMException('test microphone denied','NotAllowedError');
            };
        });
        await page.goto(origin);
        await page.locator('#synth-controls input').first().waitFor();
        await page.waitForFunction(() => document.querySelector('#preset').length === 13);
        assert.equal(await page.locator('#carrier-source').inputValue(),'synth');
        await page.locator('#btn-power').click();
        await voices(page,0);
        assert.equal(await page.locator('#monitor').isChecked(),false);
        await page.locator('#monitor-route').selectOption('1');
        await page.locator('#monitor').check();
        await page.evaluate(() => document.activeElement.blur());
        await page.keyboard.down('a');
        await voices(page,1);
        await page.keyboard.up('a');
        await voices(page,0);
        const key = page.locator('#keyboard button').first();
        await key.scrollIntoViewIfNeeded();
        await key.evaluate(button => button.addEventListener('pointerdown',e => {
            button.dataset.pointer = String(e.pointerId);
        },{once:true}));
        const hit = await key.boundingBox();
        await page.mouse.move(hit.x+hit.width/2,hit.y+hit.height/2);
        await page.mouse.down();
        await voices(page,1);
        await key.dispatchEvent('pointercancel',{pointerId:Number(await key.getAttribute('data-pointer'))});
        await voices(page,0);
        await page.mouse.up();

        await page.locator('#monitor').uncheck();
        await page.locator('#midi-connect').click();
        await page.waitForFunction(() => document.querySelector('#midi-status').textContent.includes('permission denied'));
        await page.locator('#midi-connect').click();
        await page.locator('#midi-device').selectOption('local-test-midi');
        await page.locator('#midi-channel').selectOption({label:'2'});
        assert.equal(await page.locator('#monitor').isChecked(),false);
        await midi(page,0x92,60,127);
        await freshVoices(page,0);
        await midi(page,0x92,60,0);
        await midi(page,0x91,60,127);
        await midi(page,0xb1,64,127);
        await midi(page,0x91,60,0);
        await freshVoices(page,1);
        await midi(page,0xb1,64,0);
        await voices(page,0);
        await midi(page,0x91,60,101);
        await voices(page,1);
        await page.evaluate(() => {
            window.testPort.state = 'disconnected';
            window.testMIDI.onstatechange();
        });
        await voices(page,0);
        await page.evaluate(() => {
            window.testPort.state = 'connected';
            window.testMIDI.onstatechange();
        });
        await midi(page,0x91,60,101);
        await voices(page,1);
        await page.evaluate(() => window.dispatchEvent(new Event('blur')));
        await voices(page,0);

        await midi(page,0x91,60,101);
        await voices(page,1);
        await page.evaluate(() => {
            Object.defineProperty(document,'hidden',{value:true,configurable:true});
            document.dispatchEvent(new Event('visibilitychange'));
        });
        await voices(page,0);
        const lastMessage = await page.locator('#midi-activity').textContent();
        await midi(page,0x91,62,101);
        assert.equal(await page.locator('#midi-activity').textContent(),lastMessage);
        await page.evaluate(() => {
            delete document.hidden;
            document.dispatchEvent(new Event('visibilitychange'));
        });

        await page.locator('#chord-capture').click();
        await midi(page,0x91,48,100);
        await midi(page,0x91,52,100);
        await midi(page,0x91,55,100);
        await page.locator('#chord-capture').click();
        await page.waitForFunction(() => document.querySelector('#chord-memory').textContent === '+0 · +4 · +7');
        await midi(page,0xb1,120,0);
        await voices(page,0);
        await page.locator('#play-mode').selectOption({index:2});
        await midi(page,0x91,50,100);
        await voices(page,3);
        await midi(page,0xb1,123,0);
        await voices(page,0);

        const nativePresets = JSON.parse(readFileSync('web/carrier-presets.json'));
        const m2 = JSON.parse(readFileSync('web/presets.json')).presets[0].settings;
        const settings = {kind:'picopunk-performance',version:1,
            synth:{parameters:nativePresets.presets[2].parameters},
            vocoder:{version:1,settings:m2},
            performance:{mode:1,chord:2,inversion:1,scale:0,key:0,memory:[0,4,7,-1,-1,-1,-1,-1]}};
        await file(page,{...settings,version:2});
        await page.waitForFunction(() => document.querySelector('#preset-status').textContent.includes('Invalid'));
        await page.evaluate(() => {
            const text = File.prototype.text;
            const input = document.querySelector('#preset-import');
            const handler = input.onchange;
            input.onchange = function (...args) {
                window.finishImport = null;
                window.importDone = handler.apply(this,args);
                return window.importDone;
            };
            File.prototype.text = function () {
                return new Promise(resolve => {
                    window.finishImport = () => resolve(text.call(this));
                });
            };
        });
        await file(page,settings);
        await page.waitForFunction(() => window.finishImport);
        await page.locator('#slot').selectOption({index:1});
        await page.evaluate(async () => { window.finishImport(); await window.importDone; });
        assert.equal(await page.locator('#play-mode').evaluate(e => e.selectedIndex),2);
        await file(page,settings);
        await page.evaluate(async () => { window.finishImport(); await window.importDone; });
        await page.waitForFunction(() => document.querySelector('#preset-status').textContent === 'Imported');
        assert.equal(await page.locator('#play-mode').evaluate(e => e.selectedIndex),1);
        assert.equal(await page.locator('#voice-layout').inputValue(),'1');
        assert.equal(await page.locator('#monitor').isChecked(),false);
        await page.locator('#synth-preset').selectOption('glass-voices');
        assert.equal(await page.locator('#voice-layout').inputValue(),'1');
        await page.locator('#performance-preset').selectOption('precision');
        await page.waitForFunction(() => document.querySelector('#voice-layout').value === '2');
        assert.equal(await page.locator('#synth-preset').inputValue(),'precision-carrier');
        await page.locator('#carrier-source').selectOption('tones');
        await page.waitForFunction(() => document.querySelector('#meter').textContent.includes('Carrier -'));
        await page.locator('#monitor-route').selectOption('0');
        await page.locator('#capture').click();
        await page.waitForFunction(() => /B -[0-9.]+ dBFS/.test(document.querySelector('#matching').textContent));
        await page.locator('#monitor').check();
        await page.locator('#modulator').selectOption('mic');
        await page.waitForFunction(() => document.querySelector('#status-detail').textContent.includes('test microphone denied'));
        assert.equal(await page.locator('#monitor').isChecked(),false);
        assert((await page.locator('#matching').textContent()).includes('B unmeasured'));
        await page.locator('#btn-power').click();
        assert.equal(await page.locator('#monitor').isChecked(),false);
        assert.equal(await page.locator('#status-text').textContent(),'OFFLINE');
        assert.deepEqual(errors,[]);
        console.log('Chromium worklet, keyboard, MIDI lifecycle, imports, slot B capture and microphone mute passed');
    } finally {
        await browser.close();
    }
})().catch(error => { console.error(error); process.exitCode = 1; }).finally(() => server.close());
