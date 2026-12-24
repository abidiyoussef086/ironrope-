// What both build scripts put on the page.
import { gzipSync } from "node:zlib";
import { readdirSync, readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

export const here = dirname(fileURLToPath(import.meta.url));
export const root = join(here, "../..");
const looks = readFileSync(join(root, "Config/WrestlerLooks.json"), "utf8");

const SIZES = { u1: 1, u2: 2, i2: 2, f4: 4 };

/** Shrinks people.bin: 16-bit steps between neighbors, low and high bytes apart, then gzip. unpack in page.html reverses it. */
function pack(layout, bin) {
	const entries = [], parts = [];
	const find = (value) => {
		if (value?.type) entries.push(value);
		else if (value && typeof value === "object") Object.values(value).forEach(find);
	};
	find(layout);
	entries.sort((a, b) => a.at - b.at);
	const plan = entries.map(({ at, count, type }) => {
		if (type === "u1") { parts.push(bin.subarray(at, at + count)); return [at, count, type, 0]; }
		const view = new DataView(bin.buffer, bin.byteOffset + at, count * SIZES[type]);
		const raw = Array.from({ length: count }, (_, i) => (type === "f4" ? view.getFloat32(i * 4, true) : view.getUint16(i * 2, true)));
		const scale = type === "f4" ? raw.reduce((most, value) => Math.max(most, Math.abs(value)), 1e-9) / 32767 : 1;
		const out = Buffer.alloc(count * 2);
		const whole = raw.map((value) => Math.round(value / scale));
		whole.forEach((value, i) => {
			const step = (value - (whole[i - 3] ?? 0)) & 0xffff;
			// Small steps up and down both get a zero high byte.
			const folded = step & 0x8000 ? ((~step & 0x7fff) << 1) | 1 : step << 1;
			out[i] = folded & 255;
			out[count + i] = folded >> 8;
		});
		parts.push(out);
		return [at, count, type, scale];
	});
	return { plan, size: bin.length, bytes: gzipSync(Buffer.concat(parts), { level: 9 }).toString("base64") };
}

/** Bodies, hair and pictures as one script, so the finished page needs no other files. */
export function peopleData(packed = false) {
	const layout = JSON.parse(readFileSync(join(here, "people/people.json"), "utf8"));
	const bin = readFileSync(join(here, "people/people.bin"));
	const people = { layout, ...(packed ? pack(layout, bin) : { bytes: bin.toString("base64") }) };
	const pictures = Object.fromEntries(["people", "art"].flatMap((folder) => readdirSync(join(here, folder)).filter((name) => name.endsWith(".webp"))
		.map((name) => [name.replace(".webp", ""), `data:image/webp;base64,${readFileSync(join(here, folder, name)).toString("base64")}`])));
	return `PEOPLE=${JSON.stringify(people)};PICTURES=${JSON.stringify(pictures)};`;
}

export const sharedOptions = {
	bundle: true, minify: true, write: false, format: "iife", target: "es2022",
	loader: { ".worklet.js": "text", ".glsl": "text" },
	define: { PEOPLE: "globalThis.PEOPLE", PICTURES: "globalThis.PICTURES", LOOKS: JSON.stringify(JSON.parse(looks)) },
};
