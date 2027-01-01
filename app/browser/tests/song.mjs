import assert from 'node:assert/strict';
import {readFileSync, writeFileSync} from 'node:fs';
import {instantiate} from '../site/instantiate.mjs';
import {loadSong, readSong} from '../site/song.js';

// Pass grid.wasm, a desktop song with notes, effects and custom pads, and a new output path.
const [, , wasm, input, output] = process.argv;
const api = await instantiate(readFileSync(wasm));
const desktop = readFileSync(input);
const {song, patterns, master} = JSON.parse(desktop);
assert(patterns.some(pattern => pattern.cells.some(cell => cell.type === 'note')));
assert(master.effects.length);
assert(song.padAssignments.some((pad, index) => pad !== index + 1));

loadSong(api, desktop);
const downloaded = readSong(api);
const copy = JSON.parse(new TextDecoder().decode(downloaded));
assert.deepEqual(copy.patterns, patterns);
assert.deepEqual(copy.master.effects, master.effects);
assert.deepEqual(copy.song.padAssignments, song.padAssignments);
for (const bad of [new Uint8Array(), desktop.subarray(0, 64), Buffer.from('{}')]) {
    assert.throws(() => loadSong(api, bad));
    assert.deepEqual(readSong(api), downloaded);
}
loadSong(api, downloaded);
assert.deepEqual(readSong(api), downloaded);
writeFileSync(output, downloaded, {flag: 'wx'});
