// Local Mac comparison only. The integration server reads the host's HelveticaNeue.ttc.
export async function loadFonts(api) {
    const response = await fetch('/font.ttc', { cache: 'no-store', mode: 'same-origin', redirect: 'error' });
    if (!response.ok) throw new Error(`Helvetica Neue unavailable (HTTP ${response.status})`);
    const bytes = new Uint8Array(await response.arrayBuffer());
    const ptr = api.malloc(bytes.length);
    if (!ptr) throw new Error('Could not allocate font buffer');
    try {
        new Uint8Array(api.memory.buffer, ptr, bytes.length).set(bytes);
        if (!api.loadFont(ptr, bytes.length, 0, 0) || !api.loadFont(ptr, bytes.length, 1, 1))
            throw new Error('Expected Helvetica Neue Regular and Bold in the local collection');
    } finally {
        api.free(ptr);
    }
}
