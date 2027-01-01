// Sample installed faces in memory. Only the browser accesses the fonts.
export async function loadFonts(api) {
    await document.fonts.ready;
    const canvas = document.createElement('canvas');
    canvas.width = canvas.height = 96;
    const context = canvas.getContext('2d', {willReadFrequently: true});
    // Match the weight of small desktop labels after the 64px mask is thresholded.
    context.lineWidth = 2.5;
    context.lineJoin = 'round';
    const pixels = new Uint8Array(api.memory.buffer, api.glyphBuffer(), canvas.width * canvas.height);
    const sans = '"Helvetica Neue", "Segoe UI", sans-serif';
    const mono = 'Menlo, Consolas, monospace';
    const characters = Array.from({length: 224}, (_, i) => String.fromCharCode(32 + i))
        .filter(c => c < '\x7f' || c >= '\xa0').join('') + '–—‘’“”•…‹›⅓⅔←↑→↓−▲▼♭♯';
    for (const [face, font] of [sans, sans, mono].entries()) {
        context.font = (face === 1 ? '700' : '400') + ' 64px ' + font;
        for (const character of characters) {
            context.clearRect(0, 0, canvas.width, canvas.height);
            if (font === sans) context.strokeText(character, 8, 72);
            context.fillText(character, 8, 72);
            const {data} = context.getImageData(0, 0, canvas.width, canvas.height);
            for (let i = 0; i < pixels.length; ++i) pixels[i] = data[4 * i + 3];
            api.addGlyph(face, character.codePointAt(0), Math.round(context.measureText(character).width * 16));
        }
    }
    if (!api.finishFonts()) throw Error('Browser font has no labels');
}
