import assert from 'node:assert/strict';
import {test} from 'node:test';
import {listen} from '../site/input.js';

const notch = 60 / 256;

globalThis.window = new EventTarget();

function wheel(deltaX, deltaY, deltaMode = 0) {
    const canvas = Object.assign(new EventTarget(), {
        style: {}, width: 1280, height: 800,
        getAttribute: () => null, removeAttribute() {},
        getBoundingClientRect: () => ({left: 0, top: 0, width: 1280, height: 800})
    });
    let movement;
    const stop = listen(canvas, {
        mouse() {}, dispatch() {}, focus() {},
        wheel(x, y, dx, dy, ms, flags, smooth) { movement = [dx + 0, dy + 0, smooth]; }
    });
    const event = Object.assign(new Event('wheel', {cancelable: true}),
                                {clientX: 20, clientY: 30, deltaMode, deltaX, deltaY});
    canvas.dispatchEvent(event);
    stop();
    assert(event.defaultPrevented);
    return movement;
}

test('Chrome notches have desktop distance and direction on either axis', () => {
    for (const pixels of [100, 120]) {
        assert.deepEqual(wheel(0, -pixels), [0, notch, false]);
        assert.deepEqual(wheel(pixels, 0), [-notch, 0, false]);
        assert.deepEqual(wheel(0, 2 * pixels), [0, -2 * notch, false]);
    }
});

test('line and page events keep fractional and multiple turns independent of canvas size', () => {
    assert.deepEqual(wheel(0, 3, 1), [0, -notch, false]);
    assert.deepEqual(wheel(-1, 0, 1), [notch / 3, 0, false]);
    assert.deepEqual(wheel(0, -1, 2), [0, notch, false]);
    assert.deepEqual(wheel(2, 0, 2), [-2 * notch, 0, false]);
});

test('smooth wheel and trackpad distances keep both axes at JUCE point speed', () => {
    assert.deepEqual(wheel(0.25, -0.5), [-0.25 / 512, 0.5 / 512, true]);
    assert.deepEqual(wheel(0, 12), [0, -12 / 512, true]);
    assert.deepEqual(wheel(120, -30), [-120 / 512, 30 / 512, true]);
    assert.deepEqual(wheel(0, -375), [0, 375 / 512, true]);
});
