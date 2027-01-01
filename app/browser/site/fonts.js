// Sample the browser's own sans-serif face. Only glyph coverage and advances cross
// into JUCE. No local font permissions or font files are needed.
export async function loadFonts(api) {
    await document.fonts.ready;
    const canvas = document.createElement('canvas');
    canvas.width = canvas.height = 80;
    const context = canvas.getContext('2d', {willReadFrequently: true});
    const pixels = new Uint8Array(api.memory.buffer, api.glyphBuffer(), 80 * 80);
    for (const weight of [400, 700]) {
        context.font = weight + ' 64px sans-serif';
        for (let code = 32; code <= 126; ++code) {
            const character = String.fromCharCode(code);
            context.clearRect(0, 0, 80, 80);
            context.fillText(character, 4, 60);
            const {data} = context.getImageData(0, 0, 80, 80);
            for (let i = 0; i < pixels.length; ++i) pixels[i] = data[4 * i + 3];
            api.addGlyph(weight === 700, code, Math.round(context.measureText(character).width));
        }
    }
    if (!api.finishFonts()) throw Error('Browser font has no grid labels');
}
