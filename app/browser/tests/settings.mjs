import assert from 'node:assert/strict';

export async function checkSettings({call, evaluate, mouse, picture, scale, until}) {
    async function click(x, y) {
        await mouse('mousePressed', x, y);
        await mouse('mouseReleased', x, y);
    }
    async function key(name) {
        for (const type of ['keyDown', 'keyUp'])
            await call('Input.dispatchKeyEvent', {type, key: name, code: name});
    }
    const pixels = (x, y, width, height) => evaluate(`document.querySelector('canvas').getContext('2d')
        .getImageData(${[x, y, width, height].map(n => Math.round(n * scale)).join(',')}).data.join(',')`);
    const background = () => pixels(0, 0, 2, 2);
    const cursor = () => pixels(22, 128, 90, 30);
    const original = await background();

    await click(1062, 536); // Options
    await click(855, 705); // Settings
    await click(495, 590); // Skins
    await click(225, 678); // Lavender
    await until(async () => await background() !== original, 'skin applied');
    const lavender = await background();
    await click(50, 757); // Instrument colour in the notes
    await picture('settings');
    await key('Escape');
    const before = await cursor();
    await key('ArrowRight');
    await until(async () => await cursor() !== before, 'grid movement after Settings');

    await evaluate('delete document.querySelector("canvas").dataset.ready');
    await call('Page.reload');
    await until(() => evaluate('!!document.querySelector("canvas[data-ready=true]")'), 'desktop after reload');
    assert.equal(await background(), lavender);
    await click(1062, 536);
    await click(855, 705);
    await click(495, 590);
    await click(50, 757);
    const saved = () => evaluate("JSON.parse(localStorage.getItem('ribbit.desktop.settings.v1'))");
    await until(async () => (await saved())?.['look.instrumentInNotes'] === '0', 'restored note colour switched off');
    assert.equal((await saved())['look.skin'], 'Lavender');
}
