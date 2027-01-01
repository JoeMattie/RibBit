// Pointer input owns repainting. The dispatch ABI reports no dirty region.
export function schedule(api, redraw) {
    let frame = requestAnimationFrame(tick);
    function tick() {
        api.dispatch();
        if (frame !== null)
            frame = requestAnimationFrame(tick);
    }
    return () => {
        if (frame !== null)
            cancelAnimationFrame(frame);
        frame = null;
    };
}
