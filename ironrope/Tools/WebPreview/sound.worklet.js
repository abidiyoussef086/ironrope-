// Runs the game's own synthesizer on the browser's audio thread.
registerProcessor("arena-sound", class extends AudioWorkletProcessor {
	constructor({ processorOptions }) {
		super();
		const module = new WebAssembly.Module(processorOptions.bytes);
		const imports = {};
		for (const { module: from, name } of WebAssembly.Module.imports(module)) {
			(imports[from] ??= {})[name] = () => 0;
		}
		this.game = new WebAssembly.Instance(module, imports).exports;
		this.game._initialize();
		this.game.audioStart(sampleRate);
		this.excitement = 0;
		this.port.onmessage = ({ data }) => {
			if (data.cue !== undefined) this.game.audioCue(data.cue);
			else this.excitement = data.excitement;
		};
	}

	process(_, [[left, right]]) {
		const start = this.game.audioRender(left.length, this.excitement);
		const mix = new Float32Array(this.game.memory.buffer, start, left.length * 2);
		for (let i = 0; i < left.length; i++) {
			left[i] = mix[i * 2];
			right[i] = mix[i * 2 + 1];
		}
		return true;
	}
});
