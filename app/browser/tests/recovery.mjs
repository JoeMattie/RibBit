import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {instantiate} from '../site/instantiate.mjs';
import {readSong, loadSong} from '../site/song.js';
import {recover} from '../site/recovery.js';

const wasm = readFileSync(process.argv[2]);
const create = () => instantiate(wasm);

let stored = null;
let full = false;
globalThis.localStorage = {
    getItem() { return stored; },
    setItem(key, value) {
        if (full) throw new DOMException('Full', 'QuotaExceededError');
        stored = value;
    }
};
const notice = {hidden: true};
const first = await create();
const song = JSON.parse(new TextDecoder().decode(readSong(first)));
song.song.title = 'Recovery trial';
const sample = new TextEncoder().encode(JSON.stringify(song));
const save = recover(first, notice);
save();
assert.equal(stored, null);
loadSong(first, sample);
save();
const a = readSong(first);
first.showSong(1);
save();
const b = readSong(first);
assert.notDeepEqual(a, b);
const good = stored;
assert.ok(good);

full = true;
loadSong(first, sample);
save();
assert.equal(stored, good);
assert.equal(notice.hidden, false);
assert.match(notice.textContent, /not saved/i);

const second = await create();
const saveAgain = recover(second, notice);
assert.equal(second.visibleSong(), 1);
assert.deepEqual(readSong(second), b);
second.showSong(0);
assert.deepEqual(readSong(second), a);
full = false;
saveAgain();
assert.equal(notice.hidden, true);
const newer = stored;
first.showSong(0);
save();
assert.equal(stored, newer);
assert.match(notice.textContent, /another tab/i);

stored = 'damaged';
const third = await create();
const protect = recover(third, notice);
assert.equal(notice.hidden, false);
assert.match(notice.textContent, /restore/i);
loadSong(third, sample);
protect();
assert.equal(stored, 'damaged');

globalThis.localStorage.getItem = () => { throw new DOMException('Blocked', 'SecurityError'); };
notice.hidden = true;
const disabled = recover(third, notice);
assert.equal(notice.hidden, false);
assert.match(notice.textContent, /saving is off/i);
disabled();
assert.equal(stored, 'damaged');
