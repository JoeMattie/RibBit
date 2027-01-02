// These match the browser KeyPress constants and JUCE's non-Apple Command mapping.
const codes = new Map(Object.entries({
    Backspace: 8, Tab: 9, Enter: 13, Escape: 27, Delete: 127, Insert: 65542,
    ArrowUp: 65543, ArrowDown: 65544, ArrowLeft: 65545, ArrowRight: 65546,
    PageUp: 65547, PageDown: 65548, Home: 65549, End: 65550
}));
for (let i = 1; i <= 35; ++i) codes.set('F' + i, 65550 + i);

function modifiers(e) {
    return (e.shiftKey ? 1 : 0) | (e.ctrlKey || e.metaKey ? 2 : 0) | (e.altKey ? 4 : 0);
}

// WheelEvent has no device type. Recognise whole Chrome ticks on one axis
// and keep other pixel motion at JUCE's precise scrolling speed.
function unitsPerNotch({deltaMode, deltaX, deltaY}) {
    if (deltaMode === 1) return 3;
    if (deltaMode === 2) return 1;
    if (deltaX && deltaY) return;
    const pixels = deltaX || deltaY;
    if (pixels % 120 === 0) return 120;
    if (pixels % 100 === 0) return 100;
}

export function listen(canvas, api, redraw, onGesture) {
    const previousTouchAction = canvas.style.touchAction;
    const previousTabIndex = canvas.getAttribute('tabindex');
    canvas.style.touchAction = 'none';
    canvas.tabIndex = 0;
    const keys = new Map();
    let active;

    function position(e) {
        const rect = canvas.getBoundingClientRect();
        if (!rect.width || !rect.height) return;
        return {
            id: e.pointerId,
            x: (e.clientX - rect.left) * canvas.width / rect.width,
            y: (e.clientY - rect.top) * canvas.height / rect.height
        };
    }

    function flush() {
        if (api.dispatch()) redraw();
    }

    function forward(phase, event, {x, y}) {
        if (phase === 2) active = undefined;
        api.mouse(x, y);
        api.pointer(phase, x, y, performance.timeOrigin + event.timeStamp, modifiers(event));
        flush();
    }

    function cancel(event) {
        // JUCE still needs a release. Discard the grid preview before mouseUp can commit it.
        api.cancelGridPress();
        forward(2, event, active);
    }

    function input(event) {
        const down = event.type === 'pointerdown';
        if (!event.isPrimary || (active && active.id !== event.pointerId)) return;
        if (event.type === 'pointercancel' || event.type === 'lostpointercapture') {
            if (active) cancel(event);
            return;
        }
        const point = position(event);
        if (down) {
            if (active || event.button !== 0 || !point) return;
            canvas.focus({preventScroll: true});
            canvas.setPointerCapture(event.pointerId);
            if (event.isTrusted) onGesture(event);
            active = point;
            forward(0, event, active);
            if ((event.ctrlKey || event.metaKey) && api.modifiedRotatePress()) event.preventDefault();
        } else if (event.type === 'pointerup') {
            if (active) forward(2, event, point ?? active);
        } else if (active) {
            if (point && event.type === 'pointermove') forward(1, event, active = point);
        } else if (point && event.pointerType === 'mouse') {
            forward(3, event, point);
        }
    }

    function contextmenu(event) {
        if (active && event.ctrlKey && api.modifiedRotatePress()) event.preventDefault();
    }

    function wheel(event) {
        const point = position(event);
        if (!point || active) return;
        event.preventDefault();
        const units = unitsPerNotch(event);
        const scale = units ? -(60 / 256) / units : -1 / 512;
        api.mouse(point.x, point.y);
        api.wheel(point.x, point.y, event.deltaX * scale, event.deltaY * scale,
                  performance.timeOrigin + event.timeStamp, modifiers(event), !units);
        flush();
    }

    function key(event) {
        if (event.isComposing) return;
        const down = event.type === 'keydown';
        const text = [...event.key].length === 1 ? event.key.codePointAt(0) : 0;
        const code = keys.get(event.code) ?? codes.get(event.key)
            ?? (text ? event.key.toUpperCase().codePointAt(0) : 0);
        if (down) {
            keys.set(event.code, code);
            if (event.isTrusted && !event.repeat) onGesture(event);
        } else {
            keys.delete(event.code);
        }
        if (api.key(code, text, modifiers(event), +down)) event.preventDefault();
        flush();
    }

    function focus() {
        api.focus(1);
        flush();
    }

    function blur(event) {
        if (active) {
            const id = active.id;
            cancel(event);
            if (canvas.hasPointerCapture(id)) canvas.releasePointerCapture(id);
        }
        keys.clear();
        api.focus(0);
        flush();
    }

    const handlers = {
        pointerdown: input, pointermove: input, pointerleave: input, pointerup: input,
        pointercancel: input, lostpointercapture: input, contextmenu, wheel, keydown: key, keyup: key, focus, blur
    };
    for (const [type, fn] of Object.entries(handlers)) canvas.addEventListener(type, fn);
    window.addEventListener('blur', blur);
    return function cleanup() {
        window.removeEventListener('blur', blur);
        for (const [type, fn] of Object.entries(handlers)) canvas.removeEventListener(type, fn);
        blur(new Event('blur'));
        canvas.style.touchAction = previousTouchAction;
        if (previousTabIndex === null) canvas.removeAttribute('tabindex');
        else canvas.setAttribute('tabindex', previousTabIndex);
    };
}
