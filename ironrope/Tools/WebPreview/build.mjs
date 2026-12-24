// Builds Packages/Web/index.html: the whole browser preview in one file that also works offline.
// Needs Node 20+ and the Zig compiler (python3 -m pip install ziglang), then: npm install && npm run build
import { execFileSync } from "node:child_process";
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { build } from "esbuild";
import { here, peopleData, root, sharedOptions } from "./shared.mjs";

const source = join(root, "Source");

function compileGame() {
	const folder = mkdtempSync(join(tmpdir(), "ironrope-"));
	const output = join(folder, "game.wasm");
	const zig = process.env.ZIG ? [process.env.ZIG] : [process.platform === "win32" ? "python" : "python3", "-m", "ziglang"];
	try {
		execFileSync(zig[0], [...zig.slice(1), "c++", "-target", "wasm32-wasi", "-mexec-model=reactor", "-std=c++20", "-O2", "-s",
			"-Wall", "-Wextra", "-Werror", "-fno-exceptions", "-fno-rtti", "-DMATCHCORE_API=",
			"-I" + join(source, "MatchCore/Public"), "-I" + join(source, "Ironrope"),
			...["MatchRules", "MatchReferee", "WrestlingMatch", "OpponentBrain"].map((name) => join(source, `MatchCore/Private/${name}.cpp`)),
			join(source, "Ironrope/Fighter/WrestlerPose.cpp"), join(source, "Ironrope/Audio/ArenaSynth.cpp"),
			join(here, "Bridge.cpp"), "-o", output], { stdio: "inherit" });
		return readFileSync(output);
	} finally {
		rmSync(folder, { recursive: true });
	}
}

/** Reads the same companies and wrestlers as the Unreal game. */
function readConfig() {
	const lines = readFileSync(join(root, "Config/DefaultGame.ini"), "utf8").split(/\r?\n/);
	const read = (key) => lines.filter((line) => line.startsWith(`+${key}=`)).map((line) => {
		const entry = {};
		for (const [, name, text, color, plain] of line.slice(key.length + 3).matchAll(/(\w+)=(?:"([^"]*)"|\(([^)]*)\)|([^,)]+))/g)) {
			entry[name] = text ?? (color ? color.split(",").slice(0, 3).map((part) => Number(part.split("=")[1]))
				: plain === "True" ? true : plain === "False" ? false : Number(plain));
		}
		return entry;
	});
	return { promotions: read("Promotions"), wrestlers: read("Wrestlers") };
}

const wasm = compileGame();
const bundle = await build({
	...sharedOptions,
	entryPoints: [join(here, "main.js")],
	define: { ...sharedOptions.define, GAME_WASM: JSON.stringify(wasm.toString("base64")), GAME_CONFIG: JSON.stringify(readConfig()) },
});
const script = bundle.outputFiles[0].text.replaceAll("</script", "<\\/script");
const page = readFileSync(join(here, "page.html"), "utf8").replace("<!--SCRIPT-->", () => `<script>${peopleData(true)}</script>\n<script>startGame(() => {${script}});</script>`);
mkdirSync(join(root, "Packages/Web"), { recursive: true });
writeFileSync(join(root, "Packages/Web/index.html"), page);
console.log(`Packages/Web/index.html: ${(page.length / 1024).toFixed(0)} KB, game code ${(wasm.length / 1024).toFixed(0)} KB`);
