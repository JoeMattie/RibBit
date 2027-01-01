const key = 'ribbit.desktop.settings.v1';

export function restoreSettings(api) {
    let saved;
    try {
        saved = localStorage.getItem(key);
    } catch {
        // The desktop can still use its in-memory settings when storage is blocked.
        return;
    }
    if (!saved) return;
    const bytes = new TextEncoder().encode(saved);
    const address = api.malloc(bytes.length);
    try {
        new Uint8Array(api.memory.buffer, address, bytes.length).set(bytes);
        api.restoreSettings(address, bytes.length);
    } finally {
        api.free(address);
    }
}

export function saveSettings(api) {
    const address = api.changedSettings();
    if (!address) return;
    const bytes = new Uint8Array(api.memory.buffer, address);
    const saved = new TextDecoder().decode(bytes.subarray(0, bytes.indexOf(0)));
    try {
        localStorage.setItem(key, saved);
    } catch {
        console.warn('RibBit could not save settings in this browser.');
    }
}
