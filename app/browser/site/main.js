import {schedule} from './scheduling.js';
import {restoreSettings, saveSettings} from './settings.js';
import {instantiate} from './instantiate.mjs';
import {loadFonts} from './fonts.js';
import {present} from './canvas.js';
import {listenMidi} from './midi.js';
import {listen} from './input.js';
import {startAudio, prepareForPaint} from './audio.js';
import {recover} from './recovery.js';
import {serviceSongs} from './song.js';

import {serviceExport} from './export.js';
import {serviceMidi} from './exportMidi.js';

const status = document.querySelector('[role=status]');
function fail(error) {
    console.error(error);
    status.textContent = 'RibBit could not start. ' + error.message;
    status.hidden = false;
}

async function start() {
    const canvas = document.querySelector('#screen');
    const response = await fetch('./grid.wasm');
    if (!response.ok) throw Error(response.statusText);
    const api = await instantiate(await response.arrayBuffer());
    restoreSettings(api);
    await loadFonts(api);

    let paint;
    function resize() {
        canvas.width = innerWidth;
        canvas.height = innerHeight;
        paint = present(canvas, api);
    }
    resize();
    api.attach();
    const save = recover(api, document.querySelector('#recovery'));
    api.dispatch();
    paint();
    status.hidden = true;
    canvas.hidden = false;
    canvas.dataset.ready = 'true';

    // Collapse pointer and timer invalidations. Give the audio messages a
    // separate task before entering the synchronous JUCE snapshot.
    let pendingPaint;
    const redraw = () => {
        serviceSongs(api, redraw);
        serviceExport(api);
        serviceMidi(api);
        prepareForPaint();
        save();
        saveSettings(api);
        if (pendingPaint !== undefined) return;
        pendingPaint = setTimeout(() => {
            pendingPaint = undefined;
            paint();
        }, 5);
    };
    document.addEventListener('fullscreenchange', redraw);
    document.addEventListener('webkitfullscreenchange', redraw);
    const stop = schedule(api, redraw);
    const detachMidi = listenMidi(api, redraw);
    const detach = listen(canvas, api, redraw, () => startAudio(api).catch(fail));
    window.addEventListener('resize', () => {
        resize();
        redraw();
    });
    window.addEventListener('pagehide', event => {
        save();
        saveSettings(api);
        if (event.persisted) return;
        clearTimeout(pendingPaint);
        document.removeEventListener('fullscreenchange', redraw);
        document.removeEventListener('webkitfullscreenchange', redraw);
        stop();
        detachMidi();
        detach();
    });
}
start().catch(fail);
