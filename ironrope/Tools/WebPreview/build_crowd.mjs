// Redraws art/crowd.webp from the wrestler models. Only needed when the bodies, hair or clothes change.
// Needs Playwright with Chromium, and Python with Pillow: node build_crowd.mjs
import { execFileSync } from "node:child_process";
import { mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { build } from "esbuild";
import { chromium } from "playwright";
import { here, peopleData, sharedOptions } from "./shared.mjs";

const bundle = await build({ ...sharedOptions, entryPoints: [join(here, "bake_crowd.js")] });
const folder = mkdtempSync(join(tmpdir(), "ironrope-"));
const browser = await chromium.launch({ args: ["--use-angle=swiftshader", "--enable-unsafe-swiftshader"] });
try {
	writeFileSync(join(folder, "crowd.html"), `<body><script>${peopleData()}</script><script>${bundle.outputFiles[0].text}</script>`);
	const page = await browser.newPage();
	page.setDefaultTimeout(600_000);
	page.on("pageerror", (error) => console.error(error));
	await page.goto(`file://${join(folder, "crowd.html")}`);
	const image = await page.evaluate(() => window.bake());
	writeFileSync(join(folder, "crowd.png"), Buffer.from(image.split(",")[1], "base64"));
	execFileSync(process.env.PYTHON ?? "python3", ["-c", "import sys; from PIL import Image; Image.open(sys.argv[1]).save(sys.argv[2], quality=82, method=6)", join(folder, "crowd.png"), join(here, "art/crowd.webp")]);
} finally {
	await browser.close();
	rmSync(folder, { recursive: true });
}
