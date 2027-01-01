async function loadModule() {
    const response = await fetch(new URL('./engine.wasm', import.meta.url));
    if (!response.ok) throw Error('Could not load the RibBit engine');
    return WebAssembly.compile(await response.arrayBuffer());
}

export function createEngine(onStep, onError) {
    let current;

    function stop() {
        const session = current;
        if (!session) return;
        current = undefined;
        session.worker?.terminate();
        session.node?.disconnect();
        session.context.close();
        session.ready?.();
    }

    async function play(project) {
        stop();
        const context = new AudioContext();
        const session = { context, project };
        current = session;
        try {
            const [, , module] = await Promise.all([
                context.resume(),
                context.audioWorklet.addModule(new URL('./worklet.js', import.meta.url)),
                loadModule()
            ]);
            if (session !== current) return;

            // Six stereo blocks give the worker about 64 ms of headroom at 48 kHz.
            const blocks = 6;
            const node = new AudioWorkletNode(context, 'ribbit', {
                numberOfInputs: 0, outputChannelCount: [2], processorOptions: { blocks }
            });
            session.node = node;
            const worker = new Worker(new URL('./renderer.js', import.meta.url), { type: 'module' });
            session.worker = worker;
            const fail = message => {
                if (session !== current) return;
                const error = Error(message);
                if (session.reject) session.reject(error);
                else {
                    stop();
                    onError(error);
                }
            };
            worker.onerror = event => fail(event.message || 'Audio worker failed');
            node.onprocessorerror = () => fail('Audio interrupted. Press Play to try again.');
            const { port1, port2 } = new MessageChannel();
            node.port.postMessage(port1, [port1]);
            worker.postMessage({ module, blocks, project: session.project, rate: context.sampleRate, port: port2 }, [port2]);
            await new Promise((resolve, reject) => {
                session.reject = reject;
                session.ready = resolve;
                node.port.onmessage = ({ data }) => {
                    if (session !== current) return;
                    session.reject = undefined;
                    resolve();
                    onStep(data);
                };
                node.connect(context.destination);
            });
        } catch (error) {
            if (session === current) stop();
            throw error;
        }
    }

    function update(project) {
        if (!current) return;
        current.project = project;
        current.worker?.postMessage(project);
    }

    return { play, update, stop };
}
