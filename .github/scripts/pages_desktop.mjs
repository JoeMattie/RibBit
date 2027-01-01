import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';

const desktop = await WebAssembly.compile(await readFile(process.argv[2]));
const functions = WebAssembly.Module.exports(desktop)
    .filter(entry => entry.kind === 'function')
    .map(entry => entry.name);
for (const name of ['attach', 'dispatch', 'paint', 'pointer', 'prepareAudio', 'renderAudio']) {
    assert.ok(functions.includes(name), `Missing desktop export: ${name}`);
}
assert.ok(!functions.includes('fixture'), 'Test fixture in production desktop');
