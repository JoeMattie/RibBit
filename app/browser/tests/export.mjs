// node --test app/browser/tests/export.mjs
import assert from 'node:assert/strict';
import test from 'node:test';
import {serviceExport} from '../site/export.js';

test('cancelling discards a late result and the next export gets its own snapshot', t => {
    const workers = [];
    globalThis.Worker = class {
        constructor() { workers.push(this); }
        postMessage(request) { this.request = request; }
        terminate() { this.stopped = true; }
    };
    t.after(() => { delete globalThis.Worker; });
    let job = 1;
    const bytes = new Uint8Array(256);
    bytes.set([1, 2, 3], 4);
    const api = {
        exportJob: () => job,
        songBytes: () => 4,
        songSize: () => 3,
        memory: {buffer: bytes.buffer},
        exportQuality: () => 24,
        exportCut: () => true,
        malloc: () => 32,
        free() {},
        endExport(ptr, success) {
            assert.equal(success, false);
            assert.equal(new TextDecoder().decode(bytes.subarray(ptr, bytes.indexOf(0, ptr))), 'No sound');
            job = 0;
        }
    };
    serviceExport(api);
    serviceExport(api);
    assert.equal(workers.length, 1);
    bytes[4] = 9;
    assert.deepEqual(workers[0].request, {song: Uint8Array.of(1, 2, 3), quality: 24, cut: true});
    job = 0;
    serviceExport(api);
    assert.equal(workers[0].stopped, true);
    job = 2;
    serviceExport(api);
    workers[0].onmessage({data: {blob: new Blob(['stale'])}});
    assert.equal(workers[1].request.song[0], 9);
    assert.equal(job, 2);
    workers[1].onmessage({data: {message: 'No sound'}});
    assert.equal(job, 0);
    assert.equal(workers[1].stopped, true);
});

test('the WAV worker follows the sequencer and keeps the delay tail', {skip: !process.env.RIBBIT_WASM}, async t => {
    const {readFile} = await import('node:fs/promises');
    const wasm = await readFile(process.env.RIBBIT_WASM);
    const fixture = new URL('../../../songfile/format/tests/version9/Sample.rib', import.meta.url);
    const song = JSON.parse(await readFile(fixture, 'utf8'));
    song.song.tempo = 120;
    song.song.shuffle = 0;
    for (const track of song.tracks) track.solo = false;
    song.patterns = [{number: 0, cells: [{...song.patterns[0].cells[0], step: 3, pitch: 60}]}];
    song.order = [[0, null, null, null]];
    song.instruments[0].settings = {};
    song.effects[0].settings = {left: 4, right: 4, repeats: 65, high_cut: 15000, volume: 100};

    t.mock.method(globalThis, 'fetch', async () => new Response(wasm));
    globalThis.self = {};
    t.after(() => { delete globalThis.self; });
    await import('../site/export-worker.js');
    async function wav(cut, on) {
        song.effects[0].on = on;
        const data = {song: new TextEncoder().encode(JSON.stringify(song)), quality: 16, cut};
        const result = await new Promise(resolve => {
            self.postMessage = resolve;
            self.onmessage({data});
        });
        assert.ok(result.blob, result.message);
        const bytes = await result.blob.arrayBuffer();
        const header = new DataView(bytes);
        assert.equal(header.getUint32(24, true), 44100);
        assert.equal(header.getUint16(22, true), 2);
        assert.equal(header.getUint16(34, true), 16);
        return new Int16Array(bytes, 44, header.getUint32(40, true) / 2);
    }

    const wet = await wav(true, true);
    const dry = await wav(true, false);
    const tail = await wav(false, true);
    const frames = 4 * 44100;
    assert.equal(wet.length, frames * 2);
    const first = Math.floor(dry.findIndex(x => Math.abs(x) > 3) / 2);
    assert.ok(first >= 11025 && first < 11525, 'the third step starts at a quarter second');
    assert.ok(wet.some((x, i) => Math.abs(x - dry[i]) > 300), 'the delay changes the audio');
    assert.ok(tail.subarray(wet.length).some(x => Math.abs(x) > 3), 'echoes outlast the pattern');
});
