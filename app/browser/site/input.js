export function listen(canvas, api, redraw, onRelease) {
    const previousTouchAction = canvas.style.touchAction;
    canvas.style.touchAction = 'none';
    let active;

    function forward(phase, event) {
        const {x, y} = active;
        if (phase === 2) active = undefined;
        api.mouse(x, y);
        api.pointer(phase, x, y, performance.timeOrigin + event.timeStamp);
        api.dispatch();
        redraw();
        if (event.type === 'pointerup' && event.isTrusted) onRelease(event);
    }

    function input(event) {
        const down = event.type === 'pointerdown';
        if (down) {
            if (active || !event.isPrimary || event.button !== 0) return;
        } else if (active?.id !== event.pointerId) {
            return;
        }

        // Cancellation and capture loss may report (0,0). End at the last known position.
        if (event.type === 'pointercancel' || event.type === 'lostpointercapture') {
            forward(2, event);
            return;
        }
        const rect = canvas.getBoundingClientRect();
        if (!rect.width || !rect.height) {
            if (event.type === 'pointerup') forward(2, event);
            return;
        }
        if (down) canvas.setPointerCapture(event.pointerId);
        active = {
            id: event.pointerId,
            x: (event.clientX - rect.left) * canvas.width / rect.width,
            y: (event.clientY - rect.top) * canvas.height / rect.height
        };
        forward(down ? 0 : event.type === 'pointermove' ? 1 : 2, event);
    }

    const events = ['pointerdown', 'pointermove', 'pointerup', 'pointercancel', 'lostpointercapture'];
    for (const type of events) canvas.addEventListener(type, input);
    return function cleanup() {
        for (const type of events) canvas.removeEventListener(type, input);
        canvas.style.touchAction = previousTouchAction;
        if (active) {
            if (canvas.hasPointerCapture(active.id)) canvas.releasePointerCapture(active.id);
            forward(2, new Event('pointercancel'));
        }
    };
}
