// Check the launch mode once. Entering fullscreen can change display-mode.
export function fullscreenControls(browser) {
    const doc = browser.document;
    if (!doc || browser.navigator.standalone || browser.matchMedia('(display-mode: standalone)').matches)
        return null;

    const root = doc.documentElement;
    function controls(active, enter, exit) {
        return {
            active,
            async toggle() {
                try {
                    if (active()) await exit.call(doc);
                    else await enter.call(root);
                } catch {
                    // A denied request leaves the icon following the actual fullscreen element.
                }
            }
        };
    }
    if (doc.fullscreenEnabled && typeof root.requestFullscreen === 'function' && typeof doc.exitFullscreen === 'function')
        return controls(() => !!doc.fullscreenElement, root.requestFullscreen, doc.exitFullscreen);
    if (doc.webkitFullscreenEnabled && typeof root.webkitRequestFullscreen === 'function' &&
        typeof doc.webkitExitFullscreen === 'function')
        return controls(() => !!doc.webkitFullscreenElement, root.webkitRequestFullscreen, doc.webkitExitFullscreen);
    return null;
}

// Emscripten's standalone runtime imports the WASI clock and a few process calls.
function workerOnly() {
    throw Error('Audio export needs its own worker.');
}

export async function instantiate(bytes, audioExport = {
    storeSamples: workerOnly, readSamples: workerOnly, writeBytes: workerOnly,
    encodeFrames: workerOnly, readings: workerOnly
}) {
    let api;
    const view = () => new DataView(api.memory.buffer);
    const badDescriptor = 8;
    const wasi = {
        clock_time_get(id, resolution, out) {
            const ms = id === 0 ? Date.now() : performance.now();
            view().setBigUint64(out, BigInt(Math.round(ms * 1e6)), true);
            return 0;
        },
        environ_sizes_get(count, size) {
            view().setUint32(count, 0, true);
            view().setUint32(size, 0, true);
            return 0;
        },
        environ_get() { return 0; },
        fd_close() { return badDescriptor; },
        fd_read() { return badDescriptor; },
        fd_seek() { return badDescriptor; },
        fd_write(fd, vectors, count, written) {
            if (fd !== 1 && fd !== 2) return badDescriptor;
            let size = 0;
            for (let i = 0; i < count; i++) {
                const start = view().getUint32(vectors + i * 8, true);
                const length = view().getUint32(vectors + i * 8 + 4, true);
                console.warn(new TextDecoder().decode(new Uint8Array(api.memory.buffer, start, length)));
                size += length;
            }
            view().setUint32(written, size, true);
            return 0;
        }
    };
    function openManual(address) {
        const memory = new Uint8Array(api.memory.buffer);
        const url = new TextDecoder().decode(memory.subarray(address, memory.indexOf(0, address)));
        // Opening with noopener would also return null when the tab opens successfully.
        const tab = navigator.onLine && window.open('about:blank', '_blank');
        if (tab) {
            tab.opener = null;
            tab.location.replace(url);
        } else {
            window.prompt('The manual could not open. Copy its address to try again later.', url);
        }
    }
    const fullscreen = fullscreenControls(globalThis);
    const env = {
        openManual,
        canFullscreen: () => !!fullscreen,
        inFullscreen: () => fullscreen.active(),
        toggleFullscreen: () => fullscreen.toggle()
    };
    const {instance} = await WebAssembly.instantiate(bytes, {wasi_snapshot_preview1: wasi, env, audioExport});
    api = instance.exports;
    api.__wasm_call_ctors();
    return api;
}
