export function mp3Config(quality) {
    return {codec: 'mp3', sampleRate: 44100, numberOfChannels: 2, bitrate: quality * 1000};
}

async function checkEncoder(api) {
    if (!globalThis.AudioEncoder || !globalThis.AudioData) return;
    const configs = await Promise.all([128, 192, 320].map(rate => AudioEncoder.isConfigSupported(mp3Config(rate))));
    api.mp3Available(configs.every(config => config.supported));
}

export function stringAt(api, ptr) {
    const bytes = new Uint8Array(api.memory.buffer);
    return new TextDecoder().decode(bytes.subarray(ptr, bytes.indexOf(0, ptr)));
}

function finish(api, message, success) {
    const bytes = new TextEncoder().encode(message + '\0');
    const ptr = api.malloc(bytes.length);
    new Uint8Array(api.memory.buffer, ptr, bytes.length).set(bytes);
    api.endExport(ptr, success);
    api.free(ptr);
}

function download(blob, name) {
    const link = document.createElement('a');
    link.href = URL.createObjectURL(blob);
    link.download = name;
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 60000);
}

let checked = false;
let running;
export function serviceExport(api) {
    if (!checked) {
        checked = true;
        checkEncoder(api).catch(() => api.mp3Available(false));
    }
    const job = api.exportJob();
    if (running?.job === job) return;
    running?.worker.terminate();
    running = undefined;
    if (!job) return;

    function complete({blob, message}) {
        if (job !== api.exportJob()) return;
        running?.worker.terminate();
        running = undefined;
        if (blob) download(blob, stringAt(api, api.exportName()));
        finish(api, message, !!blob);
    }

    try {
        const ptr = api.songBytes();
        if (!ptr) throw Error('The song could not be prepared for export.');
        const song = new Uint8Array(api.memory.buffer, ptr, api.songSize()).slice();
        const worker = new Worker(new URL('./export-worker.js', import.meta.url), {type: 'module'});
        running = {job, worker};
        worker.onmessage = event => complete(event.data);
        worker.onerror = () => complete({message: 'The audio worker stopped. Try a shorter song.'});
        worker.postMessage({song, quality: api.exportQuality(), cut: api.exportCut()}, [song.buffer]);
    } catch (error) {
        complete({message: error.message});
    }
}
