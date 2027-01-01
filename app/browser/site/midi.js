import {startAudio} from './audio.js';

export function listenMidi(api, redraw, enableAudio = startAudio) {
    const button = document.querySelector('#midi');
    const status = document.querySelector('#midi-status');
    if (!navigator.requestMIDIAccess) {
        button.disabled = true;
        status.textContent = 'Web MIDI is unavailable here. Use a browser with Web MIDI over HTTPS.';
        return () => {};
    }

    const ports = new Map();
    let nextId = 0;
    let access;
    const controller = new AbortController();
    const {signal} = controller;

    function flush() {
        if (api.dispatch()) redraw();
    }

    function report() {
        status.textContent = [...ports.keys()].map(port => port.name || 'MIDI keyboard').join(', ')
            || 'No MIDI keyboards connected.';
    }

    function remove(port) {
        const id = ports.get(port);
        if (!id) return;
        ports.delete(port);
        port.onmidimessage = null;
        api.midiDisconnect(id);
        flush();
        report();
    }

    async function follow(port) {
        if (port.type !== 'input') return;
        if (port.state === 'disconnected') return remove(port);
        if (ports.has(port)) return;

        const id = ++nextId;
        ports.set(port, id);
        try {
            await port.open();
        } catch {
            if (ports.get(port) !== id) return;
            ports.delete(port);
            status.textContent = 'RibBit cannot use ' + (port.name || 'this MIDI keyboard') +
                '. Another program may be using it.';
            return;
        }
        if (ports.get(port) !== id) return;

        const name = new TextEncoder().encode((port.name || 'MIDI keyboard') + '\0');
        const address = api.malloc(name.length);
        new Uint8Array(api.memory.buffer, address, name.length).set(name);
        api.midiConnect(id, address);
        api.free(address);
        flush();
        port.onmidimessage = ({data, timeStamp}) => {
            if (ports.get(port) !== id || !document.hasFocus() || document.hidden) return;
            if (data.length !== 3 || data[0] >= 0xf0) return;
            api.midiMessage(id, ...data, performance.now() - timeStamp);
            flush();
        };
        report();
    }

    function release() {
        for (const id of ports.values()) api.midiMessage(id, 0xb0, 123, 0, 0);
        flush();
    }

    window.addEventListener('blur', release, {signal});
    document.addEventListener('visibilitychange', () => {
        if (document.hidden) release();
    }, {signal});
    button.addEventListener('click', async () => {
        button.disabled = true;
        status.textContent = 'Waiting for MIDI access…';
        try {
            [access] = await Promise.all([navigator.requestMIDIAccess(), enableAudio(api)]);
        } catch (error) {
            status.textContent = error.name === 'NotAllowedError' || error.name === 'SecurityError'
                ? 'MIDI access denied. Allow MIDI in site settings and try again.'
                : 'Could not start MIDI or audio. Try again.';
            button.disabled = false;
            return;
        }
        if (signal.aborted) return;
        document.querySelector('#screen').focus();
        button.textContent = 'MIDI enabled';
        access.onstatechange = event => follow(event.port);
        report();
        for (const port of access.inputs.values()) follow(port);
    }, {signal});

    return () => {
        controller.abort();
        if (access) access.onstatechange = null;
        for (const port of ports.keys()) remove(port);
    };
}
