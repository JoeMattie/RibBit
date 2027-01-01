export function schedule(api, redraw) {
    let frame = requestAnimationFrame(tick);
    function tick() {
        if (api.dispatch()) redraw();
        if (frame !== null)
            frame = requestAnimationFrame(tick);
    }
    return () => {
        if (frame !== null)
            cancelAnimationFrame(frame);
        frame = null;
    };
}
