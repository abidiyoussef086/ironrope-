// Draws the arena, crowd, lights and camera. Sizes and positions follow ArenaActor and MatchCameraActor.
import { Pairing } from "./holds.js";
import * as THREE from "three";
import { RoomEnvironment } from "three/addons/environments/RoomEnvironment.js";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import { EffectComposer } from "three/addons/postprocessing/EffectComposer.js";
import { OutputPass } from "three/addons/postprocessing/OutputPass.js";
import { RenderPass } from "three/addons/postprocessing/RenderPass.js";
import { ShaderPass } from "three/addons/postprocessing/ShaderPass.js";
import { UnrealBloomPass } from "three/addons/postprocessing/UnrealBloomPass.js";
import { Wrestler, picture } from "./people.js";

// Some graphics cards turn a single impossible pixel into a white screen once the glow spreads it. Drop such pixels.
const SAFE = `
	uvec4 bits = floatBitsToUint(gl_FragColor) & uvec4(0x7f800000u);
	if (any(equal(bits, uvec4(0x7f800000u)))) gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);`;
THREE.ShaderChunk.opaque_fragment += `${SAFE}\n	gl_FragColor.rgb = clamp(gl_FragColor.rgb, 0.0, 60.0);\n`;
const CLEAN = {
	uniforms: { tDiffuse: { value: null } },
	vertexShader: "varying vec2 vUv; void main() { vUv = uv; gl_Position = vec4(position.xy, 0.0, 1.0); }",
	fragmentShader: `uniform sampler2D tDiffuse; varying vec2 vUv; void main() { gl_FragColor = texture2D(tDiffuse, vUv); ${SAFE}
		gl_FragColor.rgb = clamp(gl_FragColor.rgb, 0.0, 12.0); }`,
};

const RING_HEIGHT = 100;
const RING_HALF = 300;
const ARENA_HALF = 640;
const RING_SIZE = RING_HALF * 2 + 40;
const RADIANS = Math.PI / 180;

// Unreal is X forward, Y right, Z up. Three.js is X right, Y up, Z toward the viewer.
const place = (x, y, z) => new THREE.Vector3(y, z, -x);
const size = (x, y, z) => new THREE.Vector3(y, z, x);
const paint = ([r, g, b]) => new THREE.Color(r, g, b);

const NOISE = `
float noiseHash(vec3 p) { p = fract(p * 0.3183099 + 0.1) * 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float noise(vec3 p) {
	vec3 c = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
	return mix(mix(mix(noiseHash(c), noiseHash(c + vec3(1,0,0)), f.x), mix(noiseHash(c + vec3(0,1,0)), noiseHash(c + vec3(1,1,0)), f.x), f.y),
		mix(mix(noiseHash(c + vec3(0,0,1)), noiseHash(c + vec3(1,0,1)), f.x), mix(noiseHash(c + vec3(0,1,1)), noiseHash(c + vec3(1,1,1)), f.x), f.y), f.z);
}`;

/** Adds a color and roughness shader to a standard material. "spot" is the position in Unreal's axes, in centimeters. */
function addShader(material, surface, { uniforms = {} } = {}) {
	material.onBeforeCompile = (shader) => {
		Object.assign(shader.uniforms, uniforms);
		const declare = Object.entries(uniforms).map(([name, { value }]) => `uniform ${value.isColor ? "vec3" : value.isTexture ? "sampler2D" : "float"} ${name};`).join("\n");
		shader.vertexShader = shader.vertexShader
			.replace("#include <common>", "#include <common>\nvarying vec3 vSpot;")
			.replace("#include <begin_vertex>", `#include <begin_vertex>
				vec3 spotWorld = (modelMatrix * vec4(position, 1.0)).xyz;
				vSpot = vec3(-spotWorld.z, spotWorld.x, spotWorld.y);`);
		shader.fragmentShader = shader.fragmentShader
			.replace("#include <common>", `#include <common>\nvarying vec3 vSpot;\n${declare}\n${NOISE}`)
			.replace("#include <color_fragment>", `#include <color_fragment>\nvec3 spot = vSpot; float rough = roughness;\n${surface}`)
			.replace("#include <roughnessmap_fragment>", "float roughnessFactor = rough;");
	};
	material.customProgramCacheKey = () => surface;
	return material;
}

const CANVAS = `
	vec2 thread = sin(spot.xy * 4.2);
	float weave = 0.95 + 0.05 * thread.x * thread.y * smoothstep(1.2, 0.3, length(fwidth(spot.xy)) * 2.0);
	float scuff = noise(vec3(spot.xy * 0.018, 3.0)) * 0.6 + noise(vec3(spot.xy * 0.11, 9.0)) * 0.4;
	float radius = length(spot.xy);
	vec3 cloth = diffuseColor.rgb * weave * mix(0.70, 1.05, scuff);
	vec4 print = texture2D(logo, vec2(0.5 + spot.y / 330.0, 0.5 + spot.x / 330.0));
	float inside = step(abs(spot.y), 165.0) * step(abs(spot.x), 165.0);
	float disc = smoothstep(181.0, 179.0, radius), border = disc * smoothstep(170.0, 172.0, radius);
	vec3 art = mix(accent * 0.08 + 0.012, print.rgb * 0.62, inside * smoothstep(0.03, 0.18, max(print.r, max(print.g, print.b))));
	art = mix(art, accent * 0.8, border);
	float edge = smoothstep(262.0, 264.0, max(abs(spot.x), abs(spot.y))) * smoothstep(274.0, 272.0, max(abs(spot.x), abs(spot.y)));
	diffuseColor.rgb = mix(cloth, accent * 0.7, edge * 0.85);
	diffuseColor.rgb = mix(diffuseColor.rgb, art, disc * mix(0.80, 1.0, smoothstep(0.2, 0.5, scuff)));
	rough = mix(0.88, 0.60, disc);`;

const ROPE = `
	float twist = sin((spot.x + spot.y) * 1.1 + spot.z * 1.6);
	diffuseColor.rgb *= mix(0.62, 1.05, smoothstep(-0.7, 0.2, twist));
	rough = 0.45;`;

/** Darkens the corners and adds a little contrast, like a broadcast camera. */
const FINISH = {
	uniforms: { tDiffuse: { value: null } },
	vertexShader: "varying vec2 vUv; void main() { vUv = uv; gl_Position = vec4(position.xy, 0.0, 1.0); }",
	fragmentShader: `uniform sampler2D tDiffuse; varying vec2 vUv; void main() {
		vec3 color = texture2D(tDiffuse, vUv).rgb;
		color = mix(color, color * color * (3.0 - 2.0 * color), 0.25);
		color = mix(vec3(dot(color, vec3(0.299, 0.587, 0.114))), color, 1.02);
		color *= 1.0 - 0.42 * smoothstep(0.35, 0.95, length((vUv - 0.5) * vec2(1.25, 1.0)));
		gl_FragColor = vec4(color, 1.0); }`,
};

/** A drawing surface used as a texture. */
function makeBanner(width, height) {
	const canvas = document.createElement("canvas");
	Object.assign(canvas, { width, height });
	const texture = new THREE.CanvasTexture(canvas);
	texture.colorSpace = THREE.SRGBColorSpace;
	texture.wrapS = THREE.RepeatWrapping;
	texture.anisotropy = 8;
	return { texture, pen: canvas.getContext("2d"), width, height };
}
const LETTERING = "'Avenir Next Condensed', 'Roboto Condensed', Impact, 'Arial Narrow', 'DejaVu Sans Condensed', sans-serif";
const css = ([r, g, b], strength = 1) => `rgb(${[r, g, b].map((value) => Math.round(255 * Math.min(1, value * strength) ** (1 / 2.2))).join(" ")})`;

const LOGOS = { "Crown Monument Wrestling": "crown", "Night Freight Wrestling": "freight", "Rooftop Riot Wrestling": "rooftop", "Cenote Libre": "cenote", "Tetsukaze Pro-Wrestling": "tetsukaze" };
const SIGNS = ["RING THE|BELL!", "3 COUNT|ME IN", "SECTION 9|IS LOUD", "WE DROVE|6 HOURS", "HARBOR|HITS HARDER", "QUILL|DRAWS FIRST", "VANE|TRAIN", "VEGA|SOARS", "ASH TO|ASH", "NO TAPPING|OUT", "MUM SAID|I COULD", "STRAND|STRIKES"];

const time = { value: 0 };
const excitement = { value: 0 };

function makeLed(brightness) {
	return new THREE.ShaderMaterial({
		uniforms: { color: { value: new THREE.Color() }, brightness: { value: brightness }, opacity: { value: 1 }, time },
		vertexShader: `varying vec3 spot; void main() { vec4 world = modelMatrix * vec4(position, 1.0);
			spot = vec3(-world.z, world.x, world.y); gl_Position = projectionMatrix * viewMatrix * world; }`,
		fragmentShader: `uniform vec3 color; uniform float brightness, opacity, time; varying vec3 spot; void main() {
			float along = spot.y + spot.x, sweep = 0.55 + 0.45 * sin(along * 0.012 - time * 2.4);
			gl_FragColor = vec4(color * sweep * brightness, opacity); }`,
	});
}

const cube = new THREE.BoxGeometry();
const tube = new THREE.CylinderGeometry(0.5, 0.5, 1, 16);

function addMesh(parent, geometry, material, at, scale, yaw = 0) {
	const mesh = new THREE.Mesh(geometry, material);
	mesh.position.copy(at);
	mesh.scale.copy(scale);
	mesh.rotation.y = -yaw;
	mesh.castShadow = mesh.receiveShadow = true;
	parent.add(mesh);
	return mesh;
}

/** Standing tall for the select screen: chest out, arms wide, breathing. */
function proudPose(values, seconds) {
	const breath = Math.sin(seconds * 1.9);
	values.set([94, 0, 3 + breath * 1.2, Math.sin(seconds * 0.5) * 3, -4, -4, 21 + breath, 21 + breath, 26, 26, 5, -5, 9, 9, -5, -5], 4);
}

export const QUALITY_NAMES = ["LOW", "MEDIUM", "HIGH"];

export class Stage {
	constructor(canvas) {
		this.renderer = new THREE.WebGLRenderer({ canvas, powerPreference: "high-performance" });
		this.renderer.toneMapping = THREE.ACESFilmicToneMapping;
		this.renderer.toneMappingExposure = 1.05;
		this.renderer.shadowMap.enabled = true;
		this.renderer.shadowMap.type = THREE.PCFShadowMap;

		this.scene = new THREE.Scene();
		this.scene.background = new THREE.Color(0.002, 0.002, 0.004);
		this.scene.fog = new THREE.Fog(0x030308, 1300, 3400);
		this.scene.environment = new THREE.PMREMGenerator(this.renderer).fromScene(new RoomEnvironment(), 0.04).texture;
		this.scene.environmentIntensity = 0.12;
		this.camera = new THREE.PerspectiveCamera(24.37, 1, 10, 6000);

		this.composer = new EffectComposer(this.renderer, new THREE.WebGLRenderTarget(1, 1, { type: THREE.HalfFloatType, samples: 4 }));
		this.composer.addPass(new RenderPass(this.scene, this.camera));
		this.composer.addPass(new ShaderPass(CLEAN));
		this.bloom = new UnrealBloomPass(new THREE.Vector2(1, 1), 0.32, 0.5, 1.0);
		this.composer.addPass(this.bloom);
		this.composer.addPass(new OutputPass());
		this.composer.addPass(new ShaderPass(FINISH));

		this.wrestlers = [null, null];
		this.focus = place(0, 0, 170);
		this.pairing = new Pairing();
		this.distance = 1000;
		this.shakeStrength = 0;
		this.beams = [];
		this.lightTime = 0;
		this.buildRing();
		this.buildStage();
		this.buildStands();
		this.buildLights();
		this.simpler = 0;
		this.frames = 0;
		this.probe = Object.assign(document.createElement("canvas"), { width: 24, height: 14 }).getContext("2d", { willReadFrequently: true });
		canvas.addEventListener("webglcontextlost", () => showTrouble("The graphics card stopped responding. Reload the page to continue."));
		this.setQuality(2);
	}

	buildRing() {
		const { scene } = this;
		const steel = new THREE.MeshStandardMaterial({ color: new THREE.Color(0.32, 0.33, 0.36), metalness: 1, roughness: 0.32, envMapIntensity: 3 });
		const floor = addShader(new THREE.MeshStandardMaterial({ color: new THREE.Color(0.02, 0.02, 0.025), metalness: 0.2 }), `
			vec2 tile = abs(fract(spot.xy / 120.0) - 0.5);
			diffuseColor.rgb *= mix(0.45, 1.0, smoothstep(0.5, 0.488, max(tile.x, tile.y))) * mix(0.7, 1.2, noise(spot * 0.03));
			rough = mix(0.22, 0.5, noise(spot * 0.02));`);
		this.canvasAccent = { value: new THREE.Color() };
		this.canvasLogo = { value: picture("logo-crown") };
		this.canvasMaterial = addShader(new THREE.MeshStandardMaterial(), CANVAS, { uniforms: { accent: this.canvasAccent, logo: this.canvasLogo } });
		this.apronBanner = makeBanner(2048, 256);
		this.barrierBanner = makeBanner(2048, 256);
		this.barrierBanner.texture.repeat.x = 2;
		const apron = new THREE.MeshStandardMaterial({ map: this.apronBanner.texture, roughness: 0.55 });
		const barrier = new THREE.MeshStandardMaterial({ map: this.barrierBanner.texture, roughness: 0.5 });
		this.primary = makeLed(1.6);
		this.accent = makeLed(1.6);
		const rope = () => addShader(new THREE.MeshPhysicalMaterial({ clearcoat: 0.4, clearcoatRoughness: 0.3 }), ROPE);
		this.ropes = [rope(), rope(), rope()];
		// The near ropes are see-through so they never hide the wrestlers.
		this.nearRopes = this.ropes.map(() => Object.assign(rope(), { transparent: true, depthWrite: false, opacity: 0.42 }));
		this.pads = [new THREE.MeshPhysicalMaterial({ roughness: 0.4, clearcoat: 0.3 }), new THREE.MeshPhysicalMaterial({ roughness: 0.4, clearcoat: 0.3 })];

		addMesh(scene, cube, floor, place(0, 0, -10), size(5200, 5200, 20));
		addMesh(scene, cube, new THREE.MeshStandardMaterial({ color: 0x08080a, roughness: 0.8 }), place(0, 0, 45), size(RING_SIZE - 12, RING_SIZE - 12, 90));
		addMesh(scene, cube, this.canvasMaterial, place(0, 0, 96), size(RING_SIZE, RING_SIZE, 8));

		const panel = new THREE.PlaneGeometry(1, 1);
		const cushion = new RoundedBoxGeometry(1, 1, 1, 3, 0.28);
		for (let side = 0; side < 4; side++) {
			const yaw = side * Math.PI / 2;
			const [c, s] = [Math.cos(yaw), Math.sin(yaw)];
			const at = (forward, right, up) => place(forward * c - right * s, forward * s + right * c, up);
			const led = (material, ...rest) => { addMesh(scene, cube, material, ...rest, yaw).castShadow = false; };
			const hang = (material, forward, up, width, height, inward) => {
				const mesh = addMesh(scene, panel, material, at(forward, 0, up), new THREE.Vector3(width, height, 1));
				mesh.rotation.y = -yaw + (inward ? 0 : Math.PI);
			};
			hang(apron, RING_SIZE / 2 - 5, 45, RING_SIZE - 12, 90, false);
			led(this.primary, at(RING_SIZE / 2, 0, 92), size(2, RING_SIZE - 4, 3));

			// Corner post, turnbuckles and pads.
			addMesh(scene, tube, steel, at(RING_HALF + 14, RING_HALF + 14, RING_HEIGHT + 30), size(11, 11, 250));
			addMesh(scene, tube, this.pads[1], at(RING_HALF + 14, RING_HALF + 14, RING_HEIGHT + 156), size(12.5, 12.5, 5));
			for (let level = 0; level < 3; level++) {
				const up = RING_HEIGHT + 45 + level * 38;
				const pad = addMesh(scene, cushion, this.pads[level % 2], at(RING_HALF - 5, RING_HALF - 5, up), size(13, 24, 26));
				pad.rotation.y = -yaw - Math.PI / 4;
				const link = addMesh(scene, tube, steel, at(RING_HALF + 6, RING_HALF + 6, up), new THREE.Vector3(3, 20, 3));
				link.rotation.set(0, -yaw - Math.PI / 4, 0);
				link.rotateX(Math.PI / 2);

				// Ropes sag slightly between the corners.
				const curve = new THREE.CatmullRomCurve3([-1, -0.5, 0, 0.5, 1].map((along) => at(RING_HALF, along * (RING_HALF - 6), up - (1 - along * along) * 2.2)));
				const mesh = new THREE.Mesh(new THREE.TubeGeometry(curve, 24, 2.3, 10), (side === 2 ? this.nearRopes : this.ropes)[level]);
				mesh.castShadow = side !== 2;
				scene.add(mesh);
			}

			// Crowd barrier, with the company's name facing the ring.
			addMesh(scene, cube, new THREE.MeshStandardMaterial({ color: 0x0a0a0d, roughness: 0.5 }), at(ARENA_HALF + 12, 0, 48), size(16, ARENA_HALF * 2 + 40, 96), yaw);
			hang(barrier, ARENA_HALF + 3.5, 46, ARENA_HALF * 2 + 6, 84, true);
			led(this.accent, at(ARENA_HALF + 3, 0, 93), size(3, ARENA_HALF * 2, 4));
		}

		// Steps up to the ring at two corners.
		for (const [x, y, yaw] of [[RING_SIZE / 2 + 30, -190, 0], [-150, RING_SIZE / 2 + 30, Math.PI / 2]]) {
			addMesh(scene, cube, steel, place(x, y, 32), size(46, 96, 64), yaw);
			addMesh(scene, cube, steel, place(x + Math.cos(yaw) * 38, y + Math.sin(yaw) * 38, 16), size(34, 96, 32), yaw);
		}
	}

	/** The entrance stage behind the ring: ramp, curtain and a big screen. */
	buildStage() {
		const dark = new THREE.MeshStandardMaterial({ color: 0x0b0b0f, roughness: 0.35, metalness: 0.4 });
		const at = (x, y, z) => place(x, y, z);
		addMesh(this.scene, cube, dark, at(1030, 0, 24), size(740, 250, 48)).castShadow = false;
		for (const side of [-1, 1]) {
			addMesh(this.scene, cube, this.primary, at(1030, side * 126, 49), size(740, 4, 4)).castShadow = false;
			addMesh(this.scene, cube, dark, at(1380, side * 262, 300), size(60, 60, 600)).castShadow = false;
			addMesh(this.scene, cube, this.accent, at(1348, side * 262, 300), size(3, 10, 560)).castShadow = false;
			addMesh(this.scene, cube, this.primary, at(1348, side * 236, 300), size(3, 4, 560)).castShadow = false;
		}
		addMesh(this.scene, cube, dark, at(1390, 0, 590), size(60, 590, 40)).castShadow = false;
		this.curtain = new THREE.ShaderMaterial({
			uniforms: { color: { value: new THREE.Color() } },
			vertexShader: "varying vec2 vUv; void main() { vUv = uv; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }",
			fragmentShader: `uniform vec3 color; varying vec2 vUv; void main() {
				float fold = 0.5 + 0.5 * sin(vUv.x * 150.0 + sin(vUv.x * 37.0) * 2.0);
				gl_FragColor = vec4(color * mix(0.02, 0.16, fold) * mix(1.0, 0.35, vUv.y), 1.0); }`,
		});
		const curtain = new THREE.Mesh(new THREE.PlaneGeometry(500, 560), this.curtain);
		curtain.position.copy(at(1385, 0, 300));
		this.scene.add(curtain);
		this.screen = new THREE.ShaderMaterial({
			uniforms: { logo: this.canvasLogo, color: { value: new THREE.Color() }, time, excitement, dim: { value: 1 } },
			vertexShader: "varying vec2 vUv; void main() { vUv = uv; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }",
			fragmentShader: `uniform sampler2D logo; uniform vec3 color; uniform float time, excitement, dim; varying vec2 vUv; void main() {
				vec2 p = (vUv - 0.5) * vec2(1.6, 1.0) * 1.04 / (0.98 + 0.03 * sin(time * 1.6));
				float rays = 0.5 + 0.5 * sin(atan(p.y, p.x) * 12.0 + time * 0.5);
				vec3 back = color * (0.05 + 0.30 * smoothstep(0.35, 0.65, rays) * smoothstep(0.95, 0.1, length(p))) * (1.0 + excitement);
				vec3 art = abs(p.x) < 0.5 && abs(p.y) < 0.5 ? texture2D(logo, p + 0.5).rgb : vec3(0.0);
				float ink = smoothstep(0.02, 0.14, max(art.r, max(art.g, art.b)));
				float grid = 0.82 + 0.18 * sin(vUv.x * 900.0) * sin(vUv.y * 640.0);
				gl_FragColor = vec4(mix(back, art * 1.25, ink) * grid * dim, 1.0); }`,
		});
		const mesh = new THREE.Mesh(new THREE.PlaneGeometry(400, 250), this.screen);
		mesh.position.copy(at(1362, 0, 190));
		this.scene.add(mesh);
	}

	buildStands() {
		const concrete = new THREE.MeshStandardMaterial({ color: new THREE.Color(0.016, 0.016, 0.021), roughness: 0.7 });
		let seed = 7;
		const random = () => ((seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) / 4294967296);
		const people = [], signs = [];
		// Side 2 is behind the camera and stays empty. Side 0 leaves room for the entrance.
		for (const side of [0, 1, 3]) {
			const yaw = side * Math.PI / 2;
			const [c, s] = [Math.cos(yaw), Math.sin(yaw)];
			for (let row = 0; row < 13; row++) {
				const forward = 735 + row * 82;
				const height = 14 + row * 40;
				const half = 620 + row * 55;
				const block = (from, to) => addMesh(this.scene, cube, concrete, place(forward * c - (from + to) / 2 * s, forward * s + (from + to) / 2 * c, height / 2), size(82, to - from, height), yaw);
				const blocks = side === 0 ? [block(-half, -300), block(300, half)] : [block(-half, half)];
				for (const mesh of blocks) mesh.castShadow = false;
				for (let seat = -half + 30; seat < half - 30; seat += 50) {
					if (side === 0 && Math.abs(seat) < 325 || random() < 0.05) continue;
					const f = forward + random() * 18 - 9, r = seat + random() * 14 - 7;
					const person = { at: place(f * c - r * s, f * s + r * c, height), who: Math.floor(random() * 24), id: random(), flip: random() < 0.5 ? -1 : 1, dim: 1 - row * 0.045 };
					people.push(person);
					if (random() < 0.055 && row > 0) signs.push({ at: person.at.clone().add(new THREE.Vector3(0, 208 + random() * 14, 6)), which: Math.floor(random() * SIGNS.length), tilt: random() * 0.24 - 0.12, id: random() });
				}
			}
		}

		// People are drawn from the sheet made by build_crowd.mjs: 24 people in three poses.
		const add = (count, geometry, material, attributes) => {
			for (const [name, width, values] of attributes) geometry.setAttribute(name, new THREE.InstancedBufferAttribute(new Float32Array(values), width));
			const mesh = new THREE.InstancedMesh(geometry, material, count);
			mesh.frustumCulled = false;
			this.scene.add(mesh);
		};
		this.crowdTint = { value: new THREE.Color() };
		const crowdUniforms = { sheet: { value: picture("crowd") }, time, excitement, tint: this.crowdTint };
		add(people.length, new THREE.PlaneGeometry(116, 252).translate(0, 120, 0), new THREE.ShaderMaterial({
			uniforms: crowdUniforms, side: THREE.DoubleSide, alphaToCoverage: true,
			vertexShader: `attribute vec3 aAt; attribute vec4 aPerson; uniform float time, excitement; varying vec2 vUv; varying float vDim, vFlash, vHeight; void main() {
				float id = aPerson.y, phase = id * 6.2831;
				float wave = sin(time * (0.7 + id) + phase * 3.0) * 0.5 + 0.5;
				float pose = wave < excitement * 1.25 - 0.05 ? 2.0 : fract(id * 37.0 + floor(time * 0.35 + id * 5.0) * 0.37) < 0.45 ? 1.0 : 0.0;
				vec3 at = position; at.x *= aPerson.z;
				at.x += sin(time * 1.3 + phase) * 1.5 * position.y / 120.0;
				at.y += abs(sin(time * (4.5 + id * 2.5) + phase)) * (pose > 1.5 ? 20.0 : 1.5) * min(1.0, excitement * 2.0 + 0.1);
				vUv = vec2((aPerson.x + uv.x) / 24.0, (2.0 - pose + uv.y) / 3.0);
				vDim = aPerson.w; vHeight = uv.y;
				vFlash = step(0.9985 - excitement * 0.006, fract(sin(id * 912.7 + floor(time * 9.0) * 7.13) * 43758.5));
				gl_Position = projectionMatrix * viewMatrix * vec4(aAt + at, 1.0); }`,
			fragmentShader: `uniform sampler2D sheet; uniform vec3 tint; uniform float excitement; varying vec2 vUv; varying float vDim, vFlash, vHeight; void main() {
				vec4 person = texture2D(sheet, vUv);
				float alpha = smoothstep(0.35, 0.65, person.a);
				if (alpha < 0.05) discard;
				vec3 color = person.rgb * vDim * mix(vec3(0.62, 0.62, 0.70), tint, 0.28) * mix(0.35, 1.0, smoothstep(0.1, 0.6, vHeight)) * (1.0 + excitement * 0.35);
				vec2 inCell = vec2(fract(vUv.x * 24.0) - 0.5, (vHeight - 0.62) * 2.1);
				color += vFlash * 4.0 * smoothstep(0.13, 0.0, length(inCell));
				gl_FragColor = vec4(color, alpha); }`,
		}), [["aAt", 3, people.flatMap(({ at }) => at.toArray())], ["aPerson", 4, people.flatMap(({ who, id, flip, dim }) => [who, id, flip, dim])]]);

		// Homemade signs.
		const sheet = makeBanner(1024, 1024);
		const papers = ["#f4f1e4", "#f7d94c", "#ff8fb8", "#8fe0ff", "#c6f28c", "#ffffff"];
		SIGNS.forEach((text, index) => {
			const [x, y] = [(index % 3) * 341, Math.floor(index / 3) * 256];
			const { pen } = sheet;
			pen.fillStyle = papers[index % papers.length];
			pen.fillRect(x, y, 341, 256);
			pen.fillStyle = ["#a01420", "#14161b", "#1d3f86"][index % 3];
			pen.textAlign = "center";
			text.split("|").forEach((line, row) => { pen.font = `900 ${Math.min(92, 520 / line.length)}px ${LETTERING}`; pen.fillText(line, x + 170, y + 108 + row * 92, 310); });
		});
		add(signs.length, new THREE.PlaneGeometry(84, 58), new THREE.ShaderMaterial({
			uniforms: { sheet: { value: sheet.texture }, time, excitement }, side: THREE.DoubleSide,
			vertexShader: `attribute vec3 aAt; attribute vec3 aSign; uniform float time, excitement; varying vec2 vUv; void main() {
				float lean = aSign.y + sin(time * 2.0 + aSign.z * 6.28) * 0.06;
				vec2 p = mat2(cos(lean), sin(lean), -sin(lean), cos(lean)) * position.xy;
				vUv = vec2((mod(aSign.x, 3.0) + uv.x) / 3.003, (3.0 - floor(aSign.x / 3.0) + uv.y) / 4.0);
				gl_Position = projectionMatrix * viewMatrix * vec4(aAt + vec3(p.x, p.y + abs(sin(time * 5.0 + aSign.z * 6.28)) * 14.0 * excitement, 0.0), 1.0); }`,
			fragmentShader: "uniform sampler2D sheet; varying vec2 vUv; void main() { gl_FragColor = vec4(texture2D(sheet, vUv).rgb * 0.6, 1.0); }",
		}), [["aAt", 3, signs.flatMap(({ at }) => at.toArray())], ["aSign", 3, signs.flatMap(({ which, tilt, id }) => [which, tilt, id])]]);
	}

	buildLights() {
		const target = place(0, 0, RING_HEIGHT);
		const spot = (at, color, intensity, angle) => {
			const light = new THREE.SpotLight(color, intensity, 0, angle * RADIANS, 0.45, 0);
			light.position.copy(at);
			light.target.position.copy(target);
			this.scene.add(light, light.target);
			return light;
		};
		this.keys = [
			spot(place(-620, -520, 1050), new THREE.Color(1, 0.93, 0.84), 1.75, 34),
			spot(place(-620, 560, 1050), new THREE.Color(1, 0.96, 0.9), 0.9, 34),
			spot(place(820, 0, 980), new THREE.Color(0.7, 0.82, 1), 2.4, 34),
		];
		for (const key of this.keys) {
			key.castShadow = true;
			key.shadow.camera.near = 300;
			key.shadow.camera.far = 2000;
			key.shadow.bias = -0.0004;
			key.shadow.normalBias = 1.2;
			key.shadow.radius = 5;
		}
		this.scene.add(new THREE.HemisphereLight(0x8fa4cc, 0x141018, 0.16));

		// Colored beams through the haze.
		const cone = new THREE.CylinderGeometry(6, 230, 1150, 40, 1, true).translate(0, -575, 0).rotateX(-Math.PI / 2);
		for (let index = 0; index < 6; index++) {
			const angle = index * Math.PI / 3;
			const at = place(Math.cos(angle) * 1050, Math.sin(angle) * 1050, 1150);
			const material = new THREE.ShaderMaterial({
				uniforms: { color: { value: new THREE.Color() }, strength: { value: 0 } },
				vertexShader: `varying float along; varying vec3 n, toEye; void main() { along = clamp(position.z / 1150.0, 0.0, 1.0);
					vec4 view = modelViewMatrix * vec4(position, 1.0); n = normalMatrix * normal; toEye = -view.xyz; gl_Position = projectionMatrix * view; }`,
				fragmentShader: `uniform vec3 color; uniform float strength; varying float along; varying vec3 n, toEye; void main() {
					float edge = pow(abs(dot(normalize(n), normalize(toEye))), 2.5);
					gl_FragColor = vec4(color * strength * edge * (1.0 - along) * 0.5, 1.0); }`,
				transparent: true, depthWrite: false, blending: THREE.AdditiveBlending, side: THREE.DoubleSide,
			});
			const mesh = new THREE.Mesh(cone, material);
			mesh.position.copy(at);
			this.scene.add(mesh);
			this.beams.push({ light: spot(at, 0xffffff, 0.5, 11), mesh, material });
		}
	}

	setQuality(level) {
		this.quality = level;
		const shadowSize = [512, 1024, 2048][level];
		this.keys.forEach((key, index) => {
			key.castShadow = level > 0 || index === 0;
			key.shadow.mapSize.setScalar(shadowSize);
			key.shadow.map?.dispose();
			key.shadow.map = null;
		});
		this.bloom.enabled = level > 0;
		this.resize();
	}

	resize() {
		const { innerWidth: width, innerHeight: height } = window;
		const ratio = Math.min(window.devicePixelRatio, [0.75, 1, 1.75][this.quality]) * (this.quality === 0 ? Math.min(1, window.devicePixelRatio) : 1);
		this.renderer.setPixelRatio(ratio);
		this.renderer.setSize(width, height, false);
		this.composer.setPixelRatio(ratio);
		this.composer.setSize(width, height);
		this.camera.aspect = width / height;
		this.camera.updateProjectionMatrix();
	}

	dress(company) {
		const primary = paint(company.PrimaryColor);
		const accent = paint(company.AccentColor);
		this.canvasMaterial.color.copy(paint(company.CanvasColor));
		this.canvasAccent.value.copy(primary);
		this.canvasLogo.value = picture(`logo-${LOGOS[company.Name]}`);
		this.primary.uniforms.color.value.copy(primary);
		this.accent.uniforms.color.value.copy(accent);
		this.screen.uniforms.color.value.copy(accent);
		this.curtain.uniforms.color.value.copy(accent);
		this.crowdTint.value.copy(primary).lerp(accent, 0.5);
		[primary, new THREE.Color(0.85, 0.85, 0.85), accent].forEach((color, level) => {
			this.ropes[2 - level].color.copy(color);
			this.nearRopes[2 - level].color.copy(color);
		});
		this.pads[0].color.copy(primary);
		this.pads[1].color.copy(accent);

		const write = ({ pen, width, height, texture }, text, back, front, stripe) => {
			pen.fillStyle = back;
			pen.fillRect(0, 0, width, height);
			pen.fillStyle = stripe;
			pen.fillRect(0, height - 26, width, 12);
			pen.fillRect(0, 14, width, 12);
			pen.fillStyle = front;
			pen.textAlign = "center";
			pen.textBaseline = "middle";
			pen.font = `900 150px ${LETTERING}`;
			pen.fillText(text.toUpperCase(), width / 2, height / 2 + 6, width * 0.9);
			texture.needsUpdate = true;
		};
		write(this.apronBanner, company.Name, css(company.PrimaryColor, 0.10), css(company.PrimaryColor), css(company.AccentColor));
		write(this.barrierBanner, company.Tagline, "#0d0d12", "#c9c9d4", css(company.PrimaryColor));
		this.beams.forEach(({ light, material }, index) => {
			light.color.copy(index % 2 === 0 ? primary : accent);
			material.uniforms.color.value.copy(light.color);
		});
	}

	setWrestler(index, look) {
		if (this.wrestlers[index]?.name === look.body) return this.wrestlers[index].wear(look);
		this.wrestlers[index]?.remove();
		this.wrestlers[index] = new Wrestler(this.scene, look.body, look);
	}

	shake(strength) {
		this.shakeStrength = Math.max(this.shakeStrength, strength);
	}

	/**
	 * View is "lineup", "wide", "close" or "edit". The match numbers follow MatchCameraActor.
	 * States are the fighters' EFighterState. Edit is { side, part, turn } while a wrestler is being dressed. Hold is the match's EHold.
	 */
	render(drawn, states, view, crowdExcitement, seconds, edit, hold) {
		const ease = (speed) => Math.min(1, seconds * speed);
		time.value += seconds;
		excitement.value = crowdExcitement;
		const editing = view === "edit";
		// Menu titles sit over the big screen.
		this.screen.uniforms.dim.value = view === "lineup" ? 0.22 : 1;
		const both = this.pairing.apply(drawn, states, hold, seconds);
		this.wrestlers.forEach((wrestler, index) => {
			const values = both[index];
			if (editing || view === "lineup") proudPose(values, time.value + index * 1.7);
			if (editing) values[3] += edit.turn;
			wrestler.root.visible = !editing || index === edit.side;
			wrestler.show(values, states[index], seconds, this.pairing.amount);
		});

		const middle = [0, 1, 2].map((axis) => (drawn[axis] + drawn[20 + axis]) / 2);
		const spread = Math.hypot(drawn[0] - drawn[20], drawn[1] - drawn[21]);
		const lineup = view === "lineup";
		if (editing) return this.renderEditor(drawn, edit, seconds, ease);
		const distance = lineup ? 760 : Math.min(1350, Math.max(620, 620 + spread * 0.95)) * (view === "close" && spread < 260 ? 0.68 : 1);
		this.focus.lerp(place(middle[0], middle[1], middle[2] + (lineup ? 88 : 75)), ease(3.5));
		this.distance += (distance - this.distance) * ease(2.5);
		this.shakeStrength -= this.shakeStrength * ease(7);
		const back = this.distance * Math.cos(17 * RADIANS);
		this.camera.position.set(
			this.focus.x + Math.sin(time.value * 71) * this.shakeStrength,
			this.focus.y + this.distance * Math.sin(17 * RADIANS) + Math.sin(time.value * 93) * this.shakeStrength,
			this.focus.z + back);
		this.camera.rotation.x = -17 * RADIANS;

		this.finishFrame(seconds, crowdExcitement);
	}

	/** Close on one wrestler, leaving the right of the screen free for the choices. */
	renderEditor(drawn, { side, part }, seconds, ease) {
		const [distance, up] = { head: [215, 158], chest: [370, 125], legs: [440, 62], body: [660, 92] }[part];
		const scale = this.wrestlers[side].stature;
		const portrait = this.camera.aspect < 1;
		const goal = place(drawn[side * 20], drawn[side * 20 + 1], drawn[side * 20 + 2] + up * scale + (portrait ? -distance * 0.12 : 0));
		goal.x += portrait ? 0 : distance * 0.115 * this.camera.aspect;
		goal.y += distance * 0.06;
		this.focus.lerp(goal, ease(7));
		this.distance += (distance * (portrait ? 1.5 : 1) - this.distance) * ease(7);
		this.camera.position.set(this.focus.x, this.focus.y + this.distance * 0.04, this.focus.z + this.distance);
		this.camera.rotation.x = -5 * RADIANS;
		this.finishFrame(seconds, 0);
	}

	finishFrame(seconds, crowdExcitement) {
		this.lightTime += seconds * (0.35 + crowdExcitement);
		this.beams.forEach(({ light, mesh, material }, index) => {
			const phase = this.lightTime + index * 1.3;
			light.target.position.copy(place(Math.sin(phase) * 420, Math.cos(phase * 0.8) * 420, RING_HEIGHT));
			light.intensity = 0.5 * (1 + crowdExcitement * 2);
			mesh.lookAt(light.target.position);
			material.uniforms.strength.value = 0.2 * (1 + crowdExcitement * 2);
		});
		if (this.simpler > 0) this.renderer.render(this.scene, this.camera); else this.composer.render(seconds);
		if (++this.frames % 40 === 20) this.checkPicture();
	}

	/** Looks at a tiny copy of the picture. If it is all white or all black, draws in a simpler way. */
	checkPicture() {
		this.probe.drawImage(this.renderer.domElement, 0, 0, 24, 14);
		const { data } = this.probe.getImageData(0, 0, 24, 14);
		let sum = 0;
		for (let i = 0; i < data.length; i += 4) sum += data[i] + data[i + 1] + data[i + 2];
		const average = sum / (24 * 14 * 3);
		this.badChecks = average > 2 && average < 235 ? 0 : (this.badChecks ?? 0) + 1;
		if (this.badChecks < 2) return;
		this.badChecks = 0;
		this.simpler++;
		if (this.simpler === 2) this.keys.forEach((key) => { key.castShadow = false; });
		if (this.simpler === 3) this.scene.environment = null;
		if (this.simpler === 4) {
			const gl = this.renderer.getContext();
			const info = gl.getExtension("WEBGL_debug_renderer_info");
			showTrouble(`The picture is not drawing correctly on this graphics card: ${gl.getParameter(info ? info.UNMASKED_RENDERER_WEBGL : gl.RENDERER)}`);
		}
	}
}
