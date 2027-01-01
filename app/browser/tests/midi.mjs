import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {instantiate} from '../site/instantiate.mjs';

const api = await instantiate(await readFile(process.argv[2]));
api.screen(1280, 800);
api.attach();
api.focus(1);
api.dispatch();
const frames = api.prepareAudio(48000);

function peak(blocks) {
    let level = 0;
    for (let i = 0; i < blocks; ++i) {
        api.dispatch();
        const address = api.renderAudio(0, 0);
        for (const sample of new Float32Array(api.memory.buffer, address, frames * 2))
            level = Math.max(level, Math.abs(sample));
    }
    return level;
}

function quiet() {
    peak(100);
    assert.ok(peak(4) < 0.0001, 'held voice did not end');
}

function play(id) {
    api.midiMessage(id, 0x91, 60, 110, 0);
    assert.ok(peak(6) > 0.001, 'no keyboard sound');
}

const name = api.malloc(5);
new Uint8Array(api.memory.buffer, name, 5).set(new TextEncoder().encode('Keys\0'));
api.midiConnect(1, name);
api.dispatch();
play(1);
api.midiMessage(1, 0x81, 60, 64, 0);
quiet();
play(1);
api.midiDisconnect(1);
api.dispatch();
quiet();
api.midiConnect(2, name);
api.dispatch();
api.midiMessage(1, 0x91, 60, 110, 0);
assert.ok(peak(6) < 0.0001, 'disconnected keyboard still plays');
play(2);
api.midiMessage(2, 0x91, 60, 0, 0);
quiet();
api.free(name);
