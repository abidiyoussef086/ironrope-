// Loads the compiled C++ game.
const bytes = Uint8Array.from(atob(GAME_WASM), (character) => character.charCodeAt(0));

export function loadGame() {
	const module = new WebAssembly.Module(bytes);
	// The game never touches files or the system, so anything it is linked against does nothing.
	const imports = {};
	for (const { module: from, name } of WebAssembly.Module.imports(module)) {
		(imports[from] ??= {})[name] = () => 0;
	}
	const game = new WebAssembly.Instance(module, imports).exports;
	game._initialize();
	return game;
}

export { bytes as gameBytes };
