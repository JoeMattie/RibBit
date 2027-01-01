import assert from 'node:assert/strict';
import test from 'node:test';
import {serviceMidi} from '../site/exportMidi.js';

test('one download owns the MIDI bytes after Wasm releases them', async t => {
    const memory = new WebAssembly.Memory({initial: 1});
    const bytes = new Uint8Array(memory.buffer);
    const name = 'Été 120 BPM.mid';
    bytes.set(new TextEncoder().encode(name + '\0'), 32);
    const data = [77, 84, 104, 100, 0, 255];
    bytes.set(data, 8);
    let pointer = 8;
    const api = {
        memory, midiData: () => pointer, midiSize: () => data.length, midiName: () => 32,
        midiRelease() {
            bytes.fill(0);
            pointer = 0;
        }
    };
    const downloads = [];
    globalThis.document = {createElement(tag) {
        assert.equal(tag, 'a');
        return {click() { downloads.push([this.download, fetch(this.href)]); }};
    }};
    t.after(() => { delete globalThis.document; });
    serviceMidi(api);
    serviceMidi(api);
    assert.equal(downloads.length, 1);
    assert.equal(downloads[0][0], name);
    const file = await (await downloads[0][1]).blob();
    assert.equal(file.type, 'audio/midi');
    assert.deepEqual([...new Uint8Array(await file.arrayBuffer())], data);
});
