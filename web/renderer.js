let engine;
let output;
let rate;
let frames = 0;
const block = 512;

function edit({ bpm, notes }) {
    engine.beginEdit(bpm);
    for (const { track, step, pitch, velocity } of notes)
        engine.note(track, step, pitch, velocity);
    engine.commitEdit();
}

function fill(samples) {
    const step = engine.render(block, frames / rate);
    const offset = Math.round(engine.stepFrame()) - frames;
    frames += block;
    const memory = engine.memory.buffer;
    samples.set(new Float32Array(memory, engine.left(), block));
    samples.set(new Float32Array(memory, engine.right(), block), block);
    output.postMessage({ samples, step, offset }, [samples.buffer]);
}

onmessage = ({ data }) => {
    if (engine) {
        edit(data);
        return;
    }

    const failure = () => { throw Error('RibBit could not render this project'); };
    engine = new WebAssembly.Instance(data.module, {
        wasi_snapshot_preview1: { fd_close: failure, fd_seek: failure, fd_write: failure },
        env: { __cxa_allocate_exception: failure, __cxa_free_exception: failure, __cxa_throw: failure }
    }).exports;
    engine._initialize();
    rate = data.rate;
    engine.prepare(rate);
    edit(data.project);
    if (!engine.play()) throw Error('Playback refused');

    output = data.port;
    output.onmessage = event => fill(event.data);
    for (let i = 0; i < data.blocks; ++i) fill(new Float32Array(block * 2));
};
