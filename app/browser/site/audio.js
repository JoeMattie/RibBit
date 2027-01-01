let device;

async function connect(context, api, output) {
    await context.audioWorklet.addModule(new URL('./audio-worklet.js', import.meta.url));
    const frames = api.prepareAudio(context.sampleRate);
    const rate = context.sampleRate;
    const normal = Math.ceil(0.042 * rate / frames) + 1;
    const gestureFrames = Math.ceil(0.110 * rate);
    const depth = Math.ceil(gestureFrames / frames) + normal;
    const node = new AudioWorkletNode(context, 'ribbit-output', {
        numberOfInputs: 0, outputChannelCount: [2], processorOptions: {depth}
    });

    // Port replies can wait behind successive paints. Count outstanding blocks
    // independently so a late reply cannot duplicate a pre-paint refill.
    let pending = 0, consumedAt = 0, underruns = 0;
    const now = () => Math.round(context.currentTime * rate);
    function fill(target) {
        const elapsed = Math.max(0, now() - consumedAt);
        let ahead = Math.max(0, pending * frames - elapsed);
        while (ahead < target && pending < depth) {
            const latency = ahead / rate + (context.baseLatency || 0) + (context.outputLatency || 0);
            const address = api.renderAudio(latency, underruns);
            const block = new Float32Array(api.memory.buffer, address, 2 * frames).slice();
            node.port.postMessage(block, [block.buffer]);
            ++pending;
            ahead += frames;
        }
    }
    node.port.onmessage = ({data}) => {
        --pending;
        consumedAt = data.consumedAt;
        underruns = data.underruns;
        if (pending < normal) fill((normal - 1) * frames + 1);
    };
    output.beforePaint = () => {
        // The input handler has already applied the key or transport command.
        // Let the extra reserve drain after that paint.
        fill(output.gesture ? gestureFrames : Math.ceil(0.052 * rate));
        output.gesture = false;
    };
    consumedAt = now();
    output.beforePaint();
    node.connect(context.destination);
    return node;
}

export function prepareForPaint() {
    device?.beforePaint?.();
}

export function startAudio(api) {
    if (!device || device.context.state === 'closed') {
        const context = new AudioContext({latencyHint: 'interactive'});
        const output = {context, gesture: true};
        output.ready = connect(context, api, output).catch(error => {
            context.close();
            throw error;
        });
        device = output;
    } else {
        device.gesture = true;
    }
    const {context, ready} = device;
    return context.state === 'running' ? ready : Promise.all([context.resume(), ready]);
}

addEventListener('pagehide', event => {
    if (!event.persisted && device)
        device.context.close();
});
