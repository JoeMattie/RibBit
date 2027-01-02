import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { runInNewContext } from 'node:vm';

const bytes = await readFile(process.argv[2]);
const unexpected = () => { throw Error('Unexpected runtime call'); };
const { instance } = await WebAssembly.instantiate(bytes, {
    wasi_snapshot_preview1: { fd_close: unexpected, fd_seek: unexpected, fd_write: unexpected },
    env: { __cxa_allocate_exception: unexpected, __cxa_free_exception: unexpected, __cxa_throw: unexpected }
});
const engine = instance.exports;
engine._initialize();
engine.prepare(48000);
engine.beginEdit(120);
engine.commitEdit();
assert.equal(engine.play(), 1);

for (let step = 0; step < 18; ++step) {
    if (step === 5) {
        engine.beginEdit(120);
        engine.note(3, 0, 69, 127);
        engine.commitEdit();
    }
    let peak = 0;
    for (let block = 0; block < 60; ++block) {
        const position = engine.render(100);
        if (block === 1) assert.equal(position, step % 16);
        for (const value of new Float32Array(engine.memory.buffer, engine.left(), 100))
            peak = Math.max(peak, Math.abs(value));
    }
    if (step < 16) assert.equal(peak, 0);
    if (step === 16) assert.ok(peak > 0.001);
}

const worker = {};
let Processor;
const messages = [];
runInNewContext(await readFile(new URL('../renderer.js', import.meta.url), 'utf8'), worker);
runInNewContext(await readFile(new URL('../worklet.js', import.meta.url), 'utf8'), {
    AudioWorkletProcessor: class {
        port = { postMessage: step => messages.push([step, frame]) };
    },
    registerProcessor: (_, processor) => { Processor = processor; }
});
const blocks = 6;
const worklet = new Processor({ processorOptions: { blocks } });
const input = { postMessage: data => output.onmessage({ data }) };
const output = { postMessage: data => input.onmessage({ data }) };
worklet.port.onmessage({ data: input });
const project = { bpm: 120, notes: [{ track: 0, step: 1, pitch: 69, velocity: 127 }] };
worker.onmessage({ data: { module: await WebAssembly.compile(bytes), rate: 48000, project, blocks, port: output } });

const audio = new Float32Array(128 * 50);
let frame;
for (frame = 0; frame < audio.length; frame += 128)
    worklet.process([], [[audio.subarray(frame, frame + 128), new Float32Array(128)]]);
const onset = audio.findIndex(value => value !== 0);
assert.ok(onset >= 6000);
assert.deepEqual(messages, [[0, 0], [1, onset - onset % 128]]);
