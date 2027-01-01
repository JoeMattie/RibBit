export function present(canvas, api) {
    const {width, height} = canvas;
    const context = canvas.getContext('2d');
    api.screen(width, height);
    api.resize(width, height);

    return function redraw() {
        const address = api.paint();
        const pixels = new Uint8ClampedArray(api.memory.buffer, address, width * height * 4);
        const image = new ImageData(pixels, width, height);
        context.putImageData(image, 0, 0);
    };
}
