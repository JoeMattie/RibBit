import assert from 'node:assert/strict';
import {setImmediate as settle} from 'node:timers/promises';

globalThis.window = new EventTarget();
globalThis.addEventListener = window.addEventListener.bind(window);
globalThis.document = new EventTarget();
const {listenMidi} = await import('../site/midi.js');
const button = new EventTarget();
const status = {};
const canvas = {focus() { document.activeElement = canvas; }};
const elements = {'#midi': button, '#midi-status': status, '#screen': canvas};
document.querySelector = selector => elements[selector];
document.hasFocus = () => true;
const log = [];
const api = {
    memory: {buffer: new ArrayBuffer(128)},
    malloc: () => 0,
    free() {},
    dispatch: () => true,
    midiConnect: id => log.push(['connect', id]),
    midiDisconnect: id => log.push(['disconnect', id]),
    midiMessage: (id, ...bytes) => log.push([id, ...bytes.slice(0, 3)])
};

const keyboard = {name: 'Keys', type: 'input', state: 'connected', async open() {}};
const access = {inputs: new Map([['a', keyboard]])};
let requests = 0;
navigator.requestMIDIAccess = async () => {
    if (++requests === 1) throw new DOMException('Denied', 'NotAllowedError');
    return access;
};
const detach = listenMidi(api, () => {}, async () => {});
assert.equal(requests, 0);
button.dispatchEvent(new Event('click'));
await settle();
assert.match(status.textContent, /denied/);
assert.equal(button.disabled, false);
assert.deepEqual(log, []);
button.dispatchEvent(new Event('click'));
await settle();
assert.equal(status.textContent, 'Keys');
assert.equal(document.activeElement, canvas);
const oldMessage = keyboard.onmidimessage;
const note = {data: [0x92, 60, 95], timeStamp: performance.now()};
oldMessage(note);
window.dispatchEvent(new Event('blur'));
document.hasFocus = () => false;
oldMessage(note);
document.hasFocus = () => true;
async function state(value) {
    keyboard.state = value;
    await access.onstatechange({port: keyboard});
}
await state('disconnected');
await state('connected');
await state('connected');
oldMessage(note);
keyboard.onmidimessage(note);
keyboard.onmidimessage({...note, data: [0x82, 60, 0]});
detach();
assert.deepEqual(log, [
    ['connect', 1], [1, 0x92, 60, 95], [1, 0xb0, 123, 0], ['disconnect', 1],
    ['connect', 2], [2, 0x92, 60, 95], [2, 0x82, 60, 0], ['disconnect', 2]
]);
assert.equal(keyboard.onmidimessage, null);
assert.equal(access.onstatechange, null);
