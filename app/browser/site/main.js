import {schedule} from './scheduling.js';
import {instantiate} from './instantiate.mjs';
import {loadFonts} from './fonts.js';
import {present} from './canvas.js';
import {listen} from './input.js';

const trial = window.trial = {
    ready: false, errors: [], before: -1, after: -1, trusted: false, peak: null, frames: 0, rate: 0
};
const fail = error => trial.errors.push(String(error?.stack || error));
window.addEventListener('error', event => fail(event.error || event.message));
window.addEventListener('unhandledrejection', event => fail(event.reason));

function render(api, context) {
    const address = api.renderSong(context.sampleRate);
    if (!address) throw Error('Playback refused');
    const frames = 32768;
    const buffer = context.createBuffer(2, frames, context.sampleRate);
    for (let channel = 0; channel < 2; ++channel) {
        const start = address + channel * frames * Float32Array.BYTES_PER_ELEMENT;
        buffer.copyToChannel(new Float32Array(api.memory.buffer, start, frames), channel);
    }
    return buffer;
}

async function play(api, event) {
    trial.after = api.noteStep();
    trial.trusted = event.isTrusted;
    const context = new AudioContext({sampleRate: 48000});
    try {
        await context.resume();
        trial.rate = context.sampleRate;
        await context.audioWorklet.addModule('./meter.js');
        const source = context.createBufferSource();
        source.buffer = render(api, context);
        const meter = new AudioWorkletNode(context, 'meter');
        source.connect(meter).connect(context.destination);
        const result = new Promise((resolve, reject) => {
            meter.port.onmessage = e => resolve(e.data);
            meter.onprocessorerror = () => reject(Error('Audio meter failed'));
        });

        // Measure before attenuation. Keep the short preview quiet on the shared Mac.
        const preview = context.createGain();
        preview.gain.value = 0.04;
        source.connect(preview).connect(context.destination);
        const start = context.currentTime;
        preview.gain.setValueAtTime(0.04, start + 0.29);
        preview.gain.linearRampToValueAtTime(0, start + 0.32);
        source.start(start);
        Object.assign(trial, await result);
    } finally {
        await context.close();
    }
}

async function start() {
    const canvas = document.querySelector('canvas');
    canvas.width = new URLSearchParams(location.search).get('width') === '1280' ? 1280 : 960;
    canvas.height = canvas.width * 5 / 8;
    const api = await instantiate(await (await fetch('./grid.wasm')).arrayBuffer());
    await loadFonts(api);
    const redraw = present(canvas, api);
    api.dispatch();
    redraw();
    trial.before = api.noteStep();
    const stop = schedule(api, redraw);
    const detach = listen(canvas, api, redraw, event => play(api, event).catch(fail));
    window.addEventListener('pagehide', event => {
        if (event.persisted) return;
        stop();
        detach();
    }, {once: true});
    trial.ready = true;
}
start().catch(fail);
