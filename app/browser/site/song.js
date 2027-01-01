export function readSong(api) {
    const address = api.songBytes();
    if (!address) throw Error('Could not prepare the song file.');
    return new Uint8Array(api.memory.buffer, address, api.songSize()).slice();
}

export function loadSong(api, bytes) {
    if (!bytes.length) throw Error('The file is empty.');
    const address = api.malloc(bytes.length);
    if (!address) throw Error('There is not enough memory to open this song.');
    try {
        new Uint8Array(api.memory.buffer, address, bytes.length).set(bytes);
        if (!api.loadSong(address, bytes.length)) throw Error('Could not open this RibBit song.');
    } finally {
        api.free(address);
    }
}

function download(api) {
    const file = new Blob([readSong(api)], {type: 'application/octet-stream'});
    const start = api.songName();
    const memory = new Uint8Array(api.memory.buffer);
    const title = new TextDecoder().decode(memory.subarray(start, memory.indexOf(0, start)));
    const link = document.createElement('a');
    link.download = (title || 'Untitled song') + '.rib';
    link.href = URL.createObjectURL(file);
    try {
        link.click();
    } finally {
        setTimeout(() => URL.revokeObjectURL(link.href), 60000);
    }
}

let lastRequest = 0;

function pickSong(api, redraw) {
    const picker = document.createElement('input');
    const request = ++lastRequest;
    picker.type = 'file';
    picker.accept = '.rib';
    picker.onchange = async () => {
        const file = picker.files[0];
        if (!file) return;
        try {
            // Leave room in the fixed Wasm heap for the JSON tree and both songs.
            if (file.size > 8 * 1024 * 1024) throw Error('File too large');
            const bytes = new Uint8Array(await file.arrayBuffer());
            if (request !== lastRequest) return;
            if (!api.songUnchanged()) throw Error('Song changed');
            loadSong(api, bytes);
        } catch {
            if (request !== lastRequest) return;
            api.songFailure(1);
        }
        api.dispatch();
        redraw();
    };
    picker.click();
}

export function serviceSongs(api, redraw) {
    const request = api.songRequest();
    if (!request) return;
    try {
        if (request === 1) pickSong(api, redraw);
        else download(api);
    } catch {
        api.songFailure(request === 1 ? 1 : 0);
    }
}
