class RibBit extends AudioWorkletProcessor {
    constructor({ processorOptions }) {
        super();
        this.blocks = processorOptions.blocks;
        this.queue = [];
        this.offset = 0;
        this.step = -1;
        this.port.onmessage = ({ data }) => {
            this.input = data;
            this.input.onmessage = event => this.queue.push(event.data);
        };
    }

    process(inputs, outputs) {
        const [left, right] = outputs[0];
        if (this.step === -1 && this.queue.length < this.blocks) return true;
        let frame = 0;
        while (frame < left.length) {
            if (!this.queue.length) throw Error('RibBit ran out of audio');
            const { samples, step, offset } = this.queue[0];
            if (this.step !== step && offset < this.offset + left.length - frame) {
                this.step = step;
                this.port.postMessage(step);
            }
            const count = samples.length / 2;
            while (frame < left.length && this.offset < count) {
                left[frame] = samples[this.offset];
                right[frame++] = samples[count + this.offset++];
            }
            if (this.offset === count) {
                this.offset = 0;
                this.queue.shift();
                this.input.postMessage(samples, [samples.buffer]);
            }
        }
        return true;
    }
}
registerProcessor('ribbit', RibBit);
