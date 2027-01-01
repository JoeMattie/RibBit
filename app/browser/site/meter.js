class Meter extends AudioWorkletProcessor {
    frames = 0;
    peak = 0;
    process(inputs) {
        const samples = inputs[0][0];
        if (!samples) return true;
        for (const value of samples) this.peak = Math.max(this.peak, Math.abs(value));
        this.frames += samples.length;
        if (this.frames < 16384) return true;
        this.port.postMessage({peak:this.peak,frames:this.frames});
        return false;
    }
}
registerProcessor('meter',Meter);
