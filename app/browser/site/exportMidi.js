export function serviceMidi(api) {
    const start = api.midiData();
    if (!start) return;

    const bytes = new Uint8Array(api.memory.buffer);
    const name = api.midiName();
    const link = document.createElement('a');
    link.download = new TextDecoder().decode(bytes.subarray(name, bytes.indexOf(0, name)));
    const file = new Blob([bytes.subarray(start, start + api.midiSize())], {type: 'audio/midi'});
    api.midiRelease();

    const url = URL.createObjectURL(file);
    link.href = url;
    link.click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
}
