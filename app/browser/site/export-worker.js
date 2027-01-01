import {instantiate} from './instantiate.mjs';
import {mp3Config, stringAt} from './export.js';

async function render({song, quality, cut}) {
    const parts = [];
    const samples = [];
    let api, message, encoder, failure;
    let frames = 0;
    if (quality > 24) {
        encoder = new AudioEncoder({
            output(chunk) {
                const bytes = new Uint8Array(chunk.byteLength);
                chunk.copyTo(bytes);
                parts.push(bytes);
            },
            error(error) { failure = error; }
        });
        encoder.configure(mp3Config(quality));
    }

    // The desktop renderer measures the whole song before writing it. Keep
    // its scratch audio outside the fixed Wasm heap, in this worker only.
    const pageSize = 262144;
    let written = 0;
    const response = await fetch(new URL('./grid.wasm', import.meta.url));
    if (!response.ok) throw Error(response.statusText);
    api = await instantiate(await response.arrayBuffer(), {
        storeSamples(ptr, size) {
            const source = new Float32Array(api.memory.buffer, ptr, size);
            for (let i = 0; i < size;) {
                const offset = written % pageSize;
                if (!offset) samples.push(new Float32Array(pageSize));
                const count = Math.min(size - i, pageSize - offset);
                samples.at(-1).set(source.subarray(i, i + count), offset);
                i += count;
                written += count;
            }
        },
        readSamples(ptr, size, start) {
            const dest = new Float32Array(api.memory.buffer, ptr, size);
            for (let i = 0; i < size;) {
                const offset = (start + i) % pageSize;
                const count = Math.min(size - i, pageSize - offset);
                dest.set(samples[Math.floor((start + i) / pageSize)].subarray(offset, offset + count), i);
                i += count;
            }
        },
        writeBytes(ptr, size) {
            parts.push(new Uint8Array(api.memory.buffer, ptr, size).slice());
        },
        encodeFrames(left, right, count) {
            const data = new Float32Array(count * 2);
            data.set(new Float32Array(api.memory.buffer, left, count));
            data.set(new Float32Array(api.memory.buffer, right, count), count);
            const block = new AudioData({format: 'f32-planar', data, sampleRate: 44100,
                numberOfChannels: 2, numberOfFrames: count, timestamp: Math.round(frames * 1e6 / 44100)});
            encoder.encode(block);
            block.close();
            frames += count;
        },
        readings(lufs, peak) {
            const value = n => Number.isFinite(n) ? n.toFixed(1) : '--';
            message = 'Integrated loudness: ' + value(lufs) + ' LUFS, Peak: ' + value(peak) + ' dBFS';
        }
    });
    const ptr = api.malloc(song.length);
    if (!ptr) throw Error('There is not enough memory for this song.');
    new Uint8Array(api.memory.buffer, ptr, song.length).set(song);
    const error = api.renderExport(ptr, song.length, quality, cut);
    if (error) throw Error(stringAt(api, error));
    if (encoder) {
        await encoder.flush();
        if (failure) throw failure;
        encoder.close();
    }
    const blob = new Blob(parts, {type: encoder ? 'audio/mpeg' : 'audio/wav'});
    return {blob, message};
}

self.onmessage = event => render(event.data).then(result => self.postMessage(result))
    .catch(error => self.postMessage({message: error.message}));
