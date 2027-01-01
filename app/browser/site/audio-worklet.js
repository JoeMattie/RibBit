class DesktopOutput extends AudioWorkletProcessor {
    constructor({processorOptions: {depth}}) {
        super();
        this.blocks = new Array(depth);
        this.read = this.write = this.offset = this.queued = this.underruns = 0;
        this.starved = true;
        this.report = {end: 0, underruns: 0};
        this.port.onmessage = ({data}) => {
            this.blocks[this.write] = data;
            this.write = (this.write + 1) % depth;
            this.queued += data.length / 2;
            this.starved = false;
        };
    }

    process(inputs, outputs) {
        const left = outputs[0][0], right = outputs[0][1];
        let i = 0;
        while (i < left.length && this.queued) {
            const block = this.blocks[this.read];
            const frames = block.length / 2;
            const count = Math.min(frames - this.offset, left.length - i);
            for (let j = 0; j < count; ++j) {
                left[i] = block[this.offset];
                right[i++] = block[frames + this.offset++];
            }
            this.queued -= count;
            if (this.offset === frames) {
                this.read = (this.read + 1) % this.blocks.length;
                this.offset = 0;
                this.report.consumedAt = currentFrame + i;
                this.report.end = this.report.consumedAt + this.queued;
                this.report.underruns = this.underruns;
                this.port.postMessage(this.report);
            }
        }
        // Web Audio clears the output before each call.
        if (i < left.length && !this.starved) {
            ++this.underruns;
            this.starved = true;
        }
        return true;
    }
}
registerProcessor('ribbit-output', DesktopOutput);
