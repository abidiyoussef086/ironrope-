// Real human wrestlers: one skinned body, fitted hair and boots, and shader clothes and ink, posed from FWrestlerPose.
import * as THREE from "three";
import gearSource from "./gear.glsl";
import skinSource from "./skin.glsl";
import { SCALP_LOOKS, codes } from "./looks.js";

const { layout, bytes } = PEOPLE;
const file = typeof bytes === "string" ? Uint8Array.from(atob(bytes), (character) => character.charCodeAt(0)).buffer : bytes;
const TYPES = { u1: Uint8Array, u2: Uint16Array, i2: Int16Array, f4: Float32Array };
const read = ({ at, count, type }) => new TYPES[type](file, at, count);

const RADIANS = Math.PI / 180;
const BONES = layout.bones;
const BONE = Object.fromEntries(BONES.map(({ name }, index) => [name, index]));
const skinIndex = read(layout.skinIndex);
const skinWeight = read(layout.skinWeight);
const bodyOf = read(layout.body.of);
const bodyIndex = read(layout.body.index);
const bodyUv = read(layout.body.uv);

// Images

const textures = new Map();
const white = new THREE.DataTexture(new Uint8Array([255, 255, 255, 255]), 1, 1);
white.needsUpdate = true;

export function picture(name) {
	if (!name) return white;
	if (!textures.has(name)) {
		const texture = new THREE.TextureLoader().load(PICTURES[name]);
		texture.colorSpace = THREE.SRGBColorSpace;
		texture.anisotropy = 8;
		if (name.startsWith("ink-")) texture.wrapS = THREE.RepeatWrapping;
		textures.set(name, texture);
	}
	return textures.get(name);
}

// Bodies

/** Neighbors of every body vertex, used for smoothing. */
const neighbors = (() => {
	const sets = new Map();
	for (let i = 0; i < bodyIndex.length; i += 3) {
		const corner = [bodyOf[bodyIndex[i]], bodyOf[bodyIndex[i + 1]], bodyOf[bodyIndex[i + 2]]];
		for (let k = 0; k < 3; k++) {
			if (!sets.has(corner[k])) sets.set(corner[k], new Set());
			sets.get(corner[k]).add(corner[(k + 1) % 3]).add(corner[(k + 2) % 3]);
		}
	}
	return [...sets].map(([vertex, near]) => [vertex, [...near]]);
})();

function normalsOf(points, of, index) {
	const normals = new Float32Array(points.length);
	const [a, b, c] = [new THREE.Vector3(), new THREE.Vector3(), new THREE.Vector3()];
	for (let i = 0; i < index.length; i += 3) {
		const corner = [of[index[i]] * 3, of[index[i + 1]] * 3, of[index[i + 2]] * 3];
		a.fromArray(points, corner[0]); b.fromArray(points, corner[1]).sub(a); c.fromArray(points, corner[2]).sub(a);
		b.cross(c);
		for (const at of corner) { normals[at] += b.x; normals[at + 1] += b.y; normals[at + 2] += b.z; }
	}
	for (let i = 0; i < normals.length; i += 3) {
		const length = Math.hypot(normals[i], normals[i + 1], normals[i + 2]) || 1;
		normals[i] /= length; normals[i + 1] /= length; normals[i + 2] /= length;
	}
	return normals;
}

function smooth(points, rounds) {
	let now = points, next = points.slice();
	for (let round = 0; round < rounds; round++) {
		for (const [vertex, near] of neighbors) {
			for (let axis = 0; axis < 3; axis++) {
				let sum = 0;
				for (const other of near) sum += now[other * 3 + axis];
				next[vertex * 3 + axis] = sum / near.length;
			}
		}
		[now, next] = [next, now === points ? points.slice() : now];
	}
	return now;
}

const spread = (values, of, width = 3) => {
	const out = new Float32Array(of.length * width);
	for (let i = 0; i < of.length; i++) for (let k = 0; k < width; k++) out[i * width + k] = values[of[i] * width + k];
	return out;
};

const bodies = new Map();
/** Points and joints of a sculpted body. Faces +Z with the wrestler's left on +X. */
function body(name) {
	if (!bodies.has(name)) {
		const points = Float32Array.from(read(layout.bodies[name]), (value) => value / 100);
		const middle = (vertices) => vertices.reduce((sum, vertex) => sum.add(new THREE.Vector3().fromArray(points, vertex * 3)), new THREE.Vector3()).divideScalar(vertices.length);
		bodies.set(name, { points, heads: BONES.map(({ head }) => middle(head)), tails: BONES.map(({ tail }) => middle(tail)) });
	}
	return bodies.get(name);
}
const rest = body("canonical");

const names = BONES.map(({ name }) => name);
/** How much each body vertex belongs to a group of bones. */
const shareOf = (pattern) => {
	const flags = names.map((name) => pattern.test(name));
	return Float32Array.from({ length: rest.points.length / 3 }, (_, v) => [0, 1, 2, 3].reduce((sum, k) => sum + (flags[skinIndex[v * 4 + k]] ? skinWeight[v * 4 + k] / 255 : 0), 0));
};
const share = { arm: shareOf(/upperarm|lowerarm|wrist|finger/), hand: shareOf(/finger/), leg: shareOf(/upperleg|lowerleg|foot|toe/), foot: shareOf(/foot|toe/), head: shareOf(/^head$|neck03/) };
const isHead = (v) => share.head[v] + (rest.points[v * 3 + 1] > 158 ? 1 : 0) > 0.5;

/** Where each vertex is along the arm, the leg and on the head. See gear.glsl. */
function limbsAt(points) {
	const out = new Float32Array(points.length / 3 * 4);
	const p = new THREE.Vector3(), line = new THREE.Vector3();
	const along = (from, to) => line.copy(to).sub(from).dot(p) / to.distanceToSquared(from) - line.dot(from) / to.distanceToSquared(from);
	for (let v = 0; v < out.length / 4; v++) {
		p.fromArray(points, v * 3);
		const at = (bone) => rest.heads[BONE[`${bone}.${p.x > 0 ? "L" : "R"}`]];
		const chain = (a, b, c) => { const first = along(at(a), at(b)); return first < 1 ? first : Math.max(1, 1 + along(at(b), at(c))); };
		const arm = Math.min(1, share.arm[v] * 2), leg = Math.min(1, share.leg[v] * 2);
		out[v * 4] = arm > 0 ? Math.max(-1, chain("upperarm01", "lowerarm01", "wrist") + share.hand[v] * 0.9) * arm - (1 - arm) : -1;
		out[v * 4 + 1] = leg > 0 ? Math.max(-1, chain("upperleg01", "lowerleg01", "foot") + share.foot[v]) * leg - (1 - leg) * 0.4 : -1;
		out[v * 4 + 3] = share.head[v] + (rest.points[v * 3 + 1] > 158 ? 1 : 0);
	}
	return out;
}

function skinned(weights, of) {
	const indices = new Uint8Array(of.length * 4), amounts = new Float32Array(of.length * 4);
	for (let i = 0; i < of.length; i++) weights(of[i], indices, amounts, i * 4);
	return [new THREE.Uint8BufferAttribute(indices, 4), new THREE.Float32BufferAttribute(amounts, 4)];
}

const bodyGeometries = new Map();
function bodyGeometry(name) {
	if (!bodyGeometries.has(name)) bodyGeometries.set(name, makeBodyGeometry(name));
	return bodyGeometries.get(name);
}

function makeBodyGeometry(name) {
	const { points } = body(name);
	const normals = normalsOf(points, bodyOf, bodyIndex);
	const soft = smooth(points, 16);
	const softNormals = normalsOf(soft, bodyOf, bodyIndex);
	const near = smooth(points, 3);
	// Shared rest positions, with vertex-level differences between bodies smoothed out so hems run straight.
	const gap = smooth(Float32Array.from(points, (value, i) => rest.points[i] - value), 10);
	const evenRest = Float32Array.from(points, (value, i) => value + gap[i]);
	const delta = new Float32Array(points.length);
	// Cloth bridges hollows and never dips under the skin, which would make its edges ragged.
	for (let i = 0; i < points.length; i += 3) {
		const sink = [0, 1, 2].reduce((sum, axis) => sum + (soft[i + axis] - points[i + axis]) * normals[i + axis], 0);
		for (let axis = 0; axis < 3; axis++) delta[i + axis] = normals[i + axis] * Math.max(0, sink);
	}
	const limb = limbsAt(evenRest);
	// How far the surface sits below its surroundings: folds and hollows get less light.
	for (let v = 0; v < points.length / 3; v++) {
		let hollow = 0;
		for (let axis = 0; axis < 3; axis++) hollow += (near[v * 3 + axis] - points[v * 3 + axis] + (soft[v * 3 + axis] - points[v * 3 + axis]) * 0.22) * normals[v * 3 + axis];
		limb[v * 4 + 2] = hollow;
	}
	const geometry = new THREE.BufferGeometry();
	const add = (attribute, values, width) => geometry.setAttribute(attribute, new THREE.Float32BufferAttribute(spread(values, bodyOf, width), width));
	add("position", points, 3); add("normal", normals, 3); add("aRest", evenRest, 3); add("aSoft", delta, 3); add("aSoftNormal", softNormals, 3); add("aLimb", limb, 4);
	geometry.setAttribute("uv", new THREE.Float32BufferAttribute(bodyUv, 2));
	const [index, weight] = skinned((v, indices, amounts, at) => {
		for (let k = 0; k < 4; k++) { indices[at + k] = skinIndex[v * 4 + k]; amounts[at + k] = skinWeight[v * 4 + k] / 255; }
	}, bodyOf);
	geometry.setAttribute("skinIndex", index); geometry.setAttribute("skinWeight", weight);
	geometry.setIndex(new THREE.Uint16BufferAttribute(bodyIndex, 1));
	return geometry;
}

/** The boots come wide at the calf. Pull them in around the shin. */
function hugLegs(points, heads) {
	const p = new THREE.Vector3(), axis = new THREE.Vector3(), line = new THREE.Line3();
	for (let i = 0; i < points.length; i += 3) {
		p.fromArray(points, i);
		const side = p.x > 0 ? "L" : "R";
		line.set(heads[BONE[`foot.${side}`]], heads[BONE[`lowerleg01.${side}`]]).closestPointToPoint(p, false, axis);
		p.lerp(axis, 0.09 * THREE.MathUtils.smoothstep(p.y, 13, 30)).toArray(points, i);
	}
}

/** Hangs hair, eyes or boots on a body. */
function fittedGeometry(part, name) {
	const source = layout.parts[part];
	const refs = read(source.refs), shares = read(source.shares), offsets = read(source.offsets), of = read(source.of), index = read(source.index);
	const place = (points) => {
		const scale = source.scale.map((entry, axis) => (entry ? Math.abs(points[entry[0] * 3 + axis] - points[entry[1] * 3 + axis]) / entry[2] : 10));
		const out = new Float32Array(refs.length);
		for (let i = 0; i < refs.length; i += 3) {
			for (let axis = 0; axis < 3; axis++) {
				for (let k = 0; k < 3; k++) out[i + axis] += points[refs[i + k] * 3 + axis] * shares[i + k];
				out[i + axis] += offsets[i + axis] * scale[axis];
			}
		}
		return out;
	};
	const points = place(body(name).points);
	if (part === "boots") hugLegs(points, body(name).heads);
	const geometry = new THREE.BufferGeometry();
	geometry.setAttribute("position", new THREE.Float32BufferAttribute(spread(points, of), 3));
	geometry.setAttribute("normal", new THREE.Float32BufferAttribute(spread(normalsOf(points, of, index), of), 3));
	geometry.setAttribute("aRest", new THREE.Float32BufferAttribute(spread(place(rest.points), of), 3));
	geometry.setAttribute("uv", new THREE.Float32BufferAttribute(read(source.uv), 2));
	const [bone, weight] = skinned((v, indices, amounts, at) => {
		const total = new Map();
		for (let k = 0; k < 3; k++) for (let j = 0; j < 4; j++) {
			const from = refs[v * 3 + k] * 4 + j;
			total.set(skinIndex[from], (total.get(skinIndex[from]) ?? 0) + skinWeight[from] / 255 * Math.max(0, shares[v * 3 + k]));
		}
		const best = [...total].sort((a, b) => b[1] - a[1]).slice(0, 4);
		const sum = best.reduce((all, [, amount]) => all + amount, 0) || 1;
		best.forEach(([which, amount], k) => { indices[at + k] = which; amounts[at + k] = amount / sum; });
	}, of);
	geometry.setAttribute("skinIndex", bone); geometry.setAttribute("skinWeight", weight);
	geometry.setIndex(new THREE.Uint16BufferAttribute(index, 1));
	return geometry;
}

/** Hair built from tapered strands that grow out of the scalp: mohawk spikes and dreadlocks. */
function strandGeometry(kind, name) {
	const { points, heads } = body(name);
	const normals = normalsOf(points, bodyOf, bodyIndex);
	const center = heads[BONE.head].clone().add(new THREE.Vector3(0, 4.5, 0.5));
	const positions = [], uvs = [], index = [], roots = [];
	let seed = 5;
	const random = () => ((seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) / 4294967296);
	const seen = new Set();
	for (const v of bodyOf) {
		if (seen.has(v)) continue;
		seen.add(v);
		const [x, y, z] = rest.points.subarray(v * 3, v * 3 + 3);
		if (!isHead(v) || Math.abs(x) > 8 || y < 157) continue;
		if (kind === "mohawk" ? Math.abs(x) < 1.5 && (y > 170.2 || (z < 4 && y > 160)) && z < 14.5 : y > (z > 11 ? 170.6 : z > 5 ? 167.5 : z > 2 ? 163 : 158.5) && Math.abs(x) < 7.4) roots.push(v);
	}
	const take = kind === "mohawk" ? 1 : Math.max(1, Math.floor(roots.length / 110));
	const sides = 5, steps = kind === "mohawk" ? 4 : 9;
	const p = new THREE.Vector3(), way = new THREE.Vector3(), across = new THREE.Vector3(), other = new THREE.Vector3();
	for (let r = 0; r < roots.length; r += take) {
		const v = roots[r];
		p.fromArray(points, v * 3);
		way.fromArray(normals, v * 3);
		if (kind === "mohawk") way.x *= 0.25; else way.y *= 0.35;
		way.add(new THREE.Vector3(random() - 0.5, random() - 0.5, random() - 0.5).multiplyScalar(0.25)).normalize();
		const back = Math.max(0, 1 - (rest.points[v * 3 + 2] + 6) / 22);
		const length = kind === "mohawk" ? 8.2 - back * 3.0 + random() * 1.6 : 15 + random() * 9;
		const thick = kind === "mohawk" ? 0.95 : 0.52 + random() * 0.12;
		p.addScaledVector(way, -0.4);
		for (let s = 0; s <= steps; s++) {
			const t = s / steps;
			across.crossVectors(way, new THREE.Vector3(0, 0, 1)).normalize();
			other.crossVectors(way, across);
			const radius = kind === "mohawk" ? thick * (1 - t) ** 0.7 + 0.03 : thick * (1 - t * 0.45) * (0.9 + 0.1 * Math.sin(s * 2.4));
			for (let k = 0; k < sides; k++) {
				const angle = k / sides * Math.PI * 2;
				const edge = p.clone().addScaledVector(across, Math.cos(angle) * radius).addScaledVector(other, Math.sin(angle) * radius);
				positions.push(edge.x, edge.y, edge.z);
				uvs.push(k / sides, t);
				if (s < steps) {
					const at = positions.length / 3 - 1, round = at - k + (k + 1) % sides;
					index.push(at, round, at + sides, round, round + sides, at + sides);
				}
			}
			p.addScaledVector(way, length / steps);
			if (kind === "dreads") {
				way.y -= 0.62;
				way.z -= 0.12;
				way.normalize();
				// Keep strands outside the skull and off the face.
				const out = p.clone().sub(center);
				const wall = out.y > -3 ? 10.2 : 8.6;
				if (out.length() < wall) p.copy(center).addScaledVector(out.normalize(), wall);
				if (p.z > center.z + 5 && Math.abs(p.x) < 7.5) p.x += Math.sign(p.x || random() - 0.5) * 1.6;
			}
		}
	}
	const all = Uint16Array.from({ length: positions.length / 3 }, (_, i) => i);
	const geometry = new THREE.BufferGeometry();
	geometry.setAttribute("position", new THREE.Float32BufferAttribute(positions, 3));
	geometry.setAttribute("aRest", new THREE.Float32BufferAttribute(positions, 3));
	geometry.setAttribute("normal", new THREE.Float32BufferAttribute(normalsOf(Float32Array.from(positions), all, index), 3));
	geometry.setAttribute("uv", new THREE.Float32BufferAttribute(uvs, 2));
	const [bone, weight] = skinned((v, indices, amounts, at) => { indices[at] = BONE.head; amounts[at] = 1; }, all);
	geometry.setAttribute("skinIndex", bone); geometry.setAttribute("skinWeight", weight);
	geometry.setIndex(index);
	return geometry;
}

// Shaders

const VERTEX_INPUTS = "attribute vec3 aRest; varying vec3 vRest;";
/** Light scatters through skin, so its shadow edge is soft and red. */
const SOFT_LIGHTS = THREE.ShaderChunk.lights_physical_pars_fragment.replace(
	/reflectedLight\.directDiffuse \+= irradiance \*/,
	`vec3 scatter = vec3(0.34, 0.13, 0.08);
	vec3 bled = clamp((vec3(dot(geometryNormal, directLight.direction)) + scatter) / (1.0 + scatter), 0.0, 1.0) * directLight.color;
	reflectedLight.directDiffuse += bled *`);
if (SOFT_LIGHTS === THREE.ShaderChunk.lights_physical_pars_fragment) throw new Error("The three.js light shader changed.");

/** Tilts the normal by a height in centimeters. */
const BUMP = `
vec3 tilt(vec3 n, vec3 eye, float height) {
	vec3 sx = dFdx(eye), sy = dFdy(eye), r1 = cross(sy, n), r2 = cross(n, sx);
	float det = dot(sx, r1);
	vec3 tilted = abs(det) * n - sign(det) * (dFdx(height) * r1 + dFdy(height) * r2);
	float size = dot(tilted, tilted);
	return size > 1e-20 ? tilted * inversesqrt(size) : n;
}`;

const glslType = (value) => (Number.isInteger(value) ? "int" : typeof value === "number" ? "float" : value.isColor ? "vec3" : "sampler2D");

function extend(material, key, uniforms, { vertexHead = "", vertexNormal = "", vertex = "", head = "", color = "", normal = "", lights = false, extra = {} }) {
	material.onBeforeCompile = (shader) => {
		Object.assign(shader.uniforms, uniforms, extra);
		shader.vertexShader = shader.vertexShader
			.replace("#include <common>", `#include <common>\n${VERTEX_INPUTS}\n${vertexHead}`)
			.replace("#include <beginnormal_vertex>", `#include <beginnormal_vertex>\n${vertexNormal}`)
			.replace("#include <begin_vertex>", `#include <begin_vertex>\nvRest = aRest;\n${vertex}`);
		shader.fragmentShader = shader.fragmentShader
			.replace("#include <common>", `#include <common>\nvarying vec3 vRest;\n${head}\n${BUMP}`)
			.replace("#include <color_fragment>", `#include <color_fragment>\nfloat rough = roughness; float raised = 0.0;\n${color}`)
			.replace("#include <roughnessmap_fragment>", "float roughnessFactor = rough;")
			.replace("#include <normal_fragment_maps>", `#include <normal_fragment_maps>\nnormal = tilt(normal, -vViewPosition, raised);\n${normal}`);
		if (lights) shader.fragmentShader = shader.fragmentShader.replace("#include <lights_physical_pars_fragment>", SOFT_LIGHTS);
	};
	material.customProgramCacheKey = () => key;
	return material;
}

const LIMB = "attribute vec3 aSoft, aSoftNormal; attribute vec4 aLimb; varying vec4 vLimb;";

/** The shadow pass has to push clothes out the same way. */
function shadowMaterial(uniforms) {
	const material = new THREE.MeshDepthMaterial({ side: THREE.DoubleSide });
	material.onBeforeCompile = (shader) => {
		Object.assign(shader.uniforms, uniforms);
		shader.vertexShader = shader.vertexShader
			.replace("#include <common>", `#include <common>\n${VERTEX_INPUTS} attribute vec3 normal; ${LIMB}\n${gearSource}`)
			.replace("#include <begin_vertex>", "#include <begin_vertex>\nGear worn = shellAt(aRest, aLimb); transformed += aSoft * worn.loose + normal * worn.thick;");
	};
	material.customProgramCacheKey = () => "gear-shadow";
	return material;
}

const v3 = () => new THREE.Vector3();
const DOWN = new THREE.Vector3(0, -1, 0);

/** The same rotation as Unreal's FRotator, for a body that faces +Z with its left on +X. */
function turned(pitch, yaw, roll) {
	const [sp, cp, sy, cy, sr, cr] = [pitch, yaw, roll].flatMap((angle) => [Math.sin(angle * RADIANS), Math.cos(angle * RADIANS)]);
	const x = [cp * cy, cp * sy, sp];
	const y = [sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp];
	const z = [-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp];
	const swap = ([a, b, c]) => new THREE.Vector3(-b, c, a);
	return new THREE.Quaternion().setFromRotationMatrix(new THREE.Matrix4().makeBasis(swap(y).negate(), swap(z), swap(x)));
}

// The order of the C++ enum EFighterState.
const STATE = { striking: 1, grappling: 2, throwing: 3, down: 6, taunting: 8, breathing: 9, pinned: 12, inHold: 14, celebrating: 15 };

export class Wrestler {
	constructor(scene, bodyName, look) {
		this.root = new THREE.Group();
		scene.add(this.root);
		this.body = body(bodyName);
		this.name = bodyName;
		this.bones = BONES.map(() => new THREE.Bone());
		BONES.forEach(({ parent }, index) => {
			const bone = this.bones[index];
			bone.position.copy(this.body.heads[index]);
			if (parent >= 0) { bone.position.sub(this.body.heads[parent]); this.bones[parent].add(bone); } else this.root.add(bone);
		});
		this.root.updateMatrixWorld(true);
		const inverses = this.body.heads.map((head) => new THREE.Matrix4().makeTranslation(-head.x, -head.y, -head.z));
		this.skeleton = new THREE.Skeleton(this.bones, inverses);
		this.turns = BONES.map(() => new THREE.Quaternion());
		this.grip = [0.3, 0.3];
		this.measure();

		const int = () => ({ value: 0 }), color = () => ({ value: new THREE.Color() }), art = () => ({ value: white });
		this.gear = { uTop: int(), uBottom: int(), uBoots: int(), uPads: int(), uHands: int(), uMask: int(), uTopPrint: int(), uBottomPrint: int(),
			uTopA: color(), uTopB: color(), uBottomA: color(), uBottomB: color(), uMaskA: color(), uMaskB: color(), uPadColor: color() };
		this.skin = { uChestInk: art(), uBackInk: art(), uLeftInk: art(), uRightInk: art(), uLegInk: art(), uLeftWrap: int(), uRightWrap: int(), uLegWrap: int(),
			uScalp: int(), uStubble: int(), uPaint: int(), uHairColor: color(), uPaintA: color(), uPaintB: color(), uTint: color() };
		this.shirt = { uShirtArt: art(), uHasArt: int() };
		this.bootColors = { uBootA: color(), uBootB: color() };
		this.parts = {};
		this.build();
		this.wear(look);
	}

	/** Lengths and rest directions the poses are fitted to. */
	measure() {
		const { heads } = this.body;
		const at = (name) => heads[BONE[name]];
		const toward = (from, to) => at(to).clone().sub(at(from)).normalize();
		this.arms = ["L", "R"].map((s) => {
			const upper = new THREE.Quaternion().setFromUnitVectors(toward(`upperarm01.${s}`, `lowerarm01.${s}`), DOWN);
			const lower = toward(`lowerarm01.${s}`, `wrist.${s}`).applyQuaternion(upper);
			const fore = new THREE.Quaternion().setFromUnitVectors(lower, DOWN).multiply(upper);
			const palmAcross = toward(`finger2-1.${s}`, `finger5-1.${s}`);
			const fingers = [1, 2, 3, 4, 5].map((finger) => {
				const along = toward(`finger${finger}-1.${s}`, `finger${finger}-3.${s}`);
				const palm = new THREE.Vector3(s === "L" ? -0.6 : 0.6, -0.8, 0);
				// The thumb folds across the palm instead of curling with the fingers.
				if (finger === 1) return along.clone().cross(palmAcross.clone().addScaledVector(palm, 0.9)).normalize();
				const axis = palmAcross.clone().addScaledVector(along, -palmAcross.dot(along)).normalize();
				// Curl toward the palm, which faces the thigh and down in the rest pose.
				if (along.clone().applyAxisAngle(axis, 0.6).sub(along).dot(palm) < 0) axis.negate();
				return axis;
			});
			return { upper, fore, fingers };
		});
		this.legs = ["L", "R"].map((s) => ({
			straightThigh: new THREE.Quaternion().setFromUnitVectors(toward(`upperleg01.${s}`, `lowerleg01.${s}`), DOWN),
			straightShin: new THREE.Quaternion().setFromUnitVectors(toward(`lowerleg01.${s}`, `foot.${s}`), DOWN),
			upper: at(`upperleg01.${s}`).distanceTo(at(`lowerleg01.${s}`)),
			lower: at(`lowerleg01.${s}`).distanceTo(at(`foot.${s}`)),
			ankle: at(`foot.${s}`).y,
			hip: at(`upperleg01.${s}`).clone().sub(heads[0]),
		}));
		// The simulation's wrestler has hips 92 cm up.
		this.stature = at("upperleg01.L").y / 92;
	}

	mesh(geometry, material, shadow = true) {
		const mesh = new THREE.SkinnedMesh(geometry, material);
		mesh.bind(this.skeleton, new THREE.Matrix4());
		mesh.frustumCulled = false;
		mesh.castShadow = shadow;
		mesh.receiveShadow = true;
		this.root.add(mesh);
		return mesh;
	}

	build() {
		const geometry = bodyGeometry(this.name);
		this.skinMaterial = extend(new THREE.MeshPhysicalMaterial({ roughness: 0.52, specularIntensity: 0.75 }), "skin", { ...this.gear, ...this.skin }, {
			lights: true,
			vertexHead: `${LIMB}\n${gearSource}`,
			// Skin under clothes is pulled in so it never pokes through.
			vertex: `vLimb = aLimb; Gear worn = gearAt(aRest, aLimb);
				if (worn.cloth != NONE) transformed += aSoft * worn.loose - normal * (worn.loose > 0.5 ? 0.7 : 0.22);
				if (uBoots > 0) transformed -= normal * 1.3 * smoothstep(1.1, 1.22, aLimb.y);`,
			head: `varying vec4 vLimb;\n${gearSource}\n${skinSource}`,
			color: `if (uBoots > 0 && vLimb.y > 1.42) discard;
				float pores = dot(diffuseColor.rgb, vec3(0.35));
				diffuseColor.rgb = paintSkin(diffuseColor.rgb, vRest, vLimb, rough, raised);
				raised += pores * 0.10 + gearNoise(vRest * 7.0) * 0.012;
				float shine = clamp(gearNoise(vRest * 0.13) * 1.35 - 0.3, 0.0, 1.0) * mix(0.75, 1.0, gearNoise(vRest * 2.6));
				rough = mix(rough, 0.30, shine * step(vLimb.w, 0.5) * 0.85); rough = mix(rough, 0.42, step(0.5, vLimb.w) * 0.4);
				diffuseColor.rgb *= 1.0 - clamp(vLimb.z * 1.1, -0.08, 0.28);`,
		});
		this.gearMaterial = extend(new THREE.MeshPhysicalMaterial({ roughness: 0.5, side: THREE.DoubleSide, sheen: 0.35, sheenRoughness: 0.55, sheenColor: 0x777777 }), "gear", { ...this.gear, ...this.shirt }, {
			vertexHead: `${LIMB}\n${gearSource}`,
			vertexNormal: "Gear worn = shellAt(aRest, aLimb); objectNormal = normalize(mix(objectNormal, aSoftNormal, worn.loose * 0.9));",
			vertex: "vLimb = aLimb; transformed += aSoft * worn.loose + normal * worn.thick;",
			head: `varying vec4 vLimb; uniform sampler2D uShirtArt; uniform int uHasArt;\n${gearSource}`,
			color: `Gear gear = gearAt(vRest, vLimb);
				if (gear.cloth == NONE || (uBoots > 0 && vLimb.y > 1.93)) discard;
				vec3 r = vRest; vec3 tint = gear.color;
				if (uHasArt > 0 && vLimb.w < 0.5 && vLimb.x < 0.0 && r.z > 2.0 && uTop > 0 && r.y > 101.0) {
					vec2 uv = vec2(0.5 + r.x / 27.0, (r.y - 113.0) / 25.0);
					if (uv.x > 0.0 && uv.x < 1.0 && uv.y > 0.0 && uv.y < 1.0) tint = mix(uTopB, tint, smoothstep(0.25, 0.75, dot(texture2D(uShirtArt, uv).rgb, vec3(0.333))));
				}
				float folds = gearNoise(vec3(r.x * 0.22, r.y * 0.10, r.z * 0.22)) + 0.5 * gearNoise(r * vec3(0.5, 0.28, 0.5) + 4.0);
				if (gear.cloth == COTTON) { rough = 0.92; raised = folds * 0.85 + gearNoise(r * 6.0) * 0.012; tint *= mix(0.78, 1.08, folds * 0.7); }
				else if (gear.cloth == STRETCH) { rough = 0.38 + 0.12 * gearNoise(r * 3.0); raised = folds * 0.10; }
				else if (gear.cloth == LEATHER) { rough = 0.34 + 0.2 * gearNoise(r * 1.2); raised = gearNoise(r * 4.5) * 0.045 + folds * 0.12; }
				else { rough = 0.85; raised = 0.10 * step(0.12, fract(vLimb.x * 24.0 + r.z * 0.10)); tint *= mix(0.82, 1.0, gearNoise(r * 2.0)); }
				diffuseColor.rgb = tint;
				if (!gl_FrontFacing) diffuseColor.rgb *= 0.35;`,
		});
		this.parts.skin = this.mesh(geometry, this.skinMaterial);
		this.parts.gear = this.mesh(geometry, this.gearMaterial);
		this.parts.gear.customDepthMaterial = shadowMaterial(this.gear);
		this.parts.gear.castShadow = false; // The body already casts nearly the same shape.

		this.eyeMaterial = new THREE.MeshPhysicalMaterial({ roughness: 0.25, clearcoat: 1, clearcoatRoughness: 0.05, transparent: false, alphaTest: 0.5, envMapIntensity: 2 });
		this.parts.eyes = this.mesh(fittedGeometry("eyes", this.name), this.eyeMaterial, false);
		this.browMaterial = new THREE.MeshStandardMaterial({ roughness: 0.8, map: picture("hair-browsThick"), transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2 });
		this.parts.brows = this.mesh(fittedGeometry("browsThick", this.name), this.browMaterial, false);
		const lashes = new THREE.MeshStandardMaterial({ roughness: 0.8, color: 0x050505, map: picture("hair-lashes"), transparent: true, depthWrite: false, side: THREE.DoubleSide });
		this.parts.lashes = this.mesh(fittedGeometry("lashes", this.name), lashes, false);

		this.bootMaterial = extend(new THREE.MeshPhysicalMaterial({ roughness: 0.4, side: THREE.DoubleSide, clearcoat: 0.25, clearcoatRoughness: 0.35 }), "boots", this.bootColors, {
			head: `uniform vec3 uBootA, uBootB;
				float creaseHash(vec2 p) { return fract(sin(dot(p, vec2(12.99, 78.23))) * 43758.5); }`,
			color: `vec3 r = vRest; float inner = abs(abs(r.x) - mix(19.8, 17.4, smoothstep(6.0, 40.0, r.y)));
				vec3 tint = uBootA;
				bool frontal = r.y > 9.0 ? r.z > 4.0 : r.z > 6.0 && r.y > 6.2 && r.z < 15.0;
				float run = r.y > 9.0 ? r.y : r.y - r.z;
				if (frontal && inner < 2.1) {
					tint = uBootA * 0.45;
					float lace = min(abs(fract(run * 0.42 + inner * 0.22) - 0.5), abs(fract(run * 0.42 - inner * 0.22) - 0.5));
					if (lace < 0.12) { tint = uBootB; raised = 0.16; }
				} else if (frontal && inner < 2.6) { tint = uBootB * 0.8; raised = 0.08; }
				if (r.y > 41.2) { tint = uBootB; raised = 0.12; }
				if (r.y < 2.4) { tint = mix(uBootB, vec3(0.75), 0.2); rough = 0.8; raised = 0.1; }
				rough += 0.10 * sin(r.y * 1.1 + sin(r.x)); raised += 0.10 * sin(r.y * 0.9 + inner * 0.8) * smoothstep(16.0, 8.0, r.y);
				diffuseColor.rgb = tint; if (!gl_FrontFacing) diffuseColor.rgb *= 0.2;`,
		});
		this.parts.boots = this.mesh(fittedGeometry("boots", this.name), this.bootMaterial);
	}

	/** Puts on a look. Its fields are listed in looks.js. */
	wear(look) {
		const setColor = (uniform, hex) => uniform.value.set(hex);
		const { gear, skin } = this;
		gear.uTop.value = codes.top.indexOf(look.top);
		gear.uTopPrint.value = Math.max(0, codes.print.indexOf(look.topPrint));
		gear.uBottom.value = codes.bottom.indexOf(look.bottom);
		gear.uBottomPrint.value = codes.print.indexOf(look.bottomPrint);
		gear.uBoots.value = codes.boots.indexOf(look.boots);
		gear.uPads.value = codes.pads.indexOf(look.pads);
		gear.uHands.value = codes.hands.indexOf(look.hands);
		gear.uMask.value = codes.mask.indexOf(look.mask);
		for (const [uniform, field] of [["uTopA", "topColor"], ["uTopB", "topTrim"], ["uBottomA", "bottomColor"], ["uBottomB", "bottomTrim"], ["uMaskA", "maskColor"], ["uMaskB", "maskTrim"], ["uPadColor", "padColor"]]) setColor(gear[uniform], look[field]);
		setColor(this.bootColors.uBootA, look.bootColor);
		setColor(this.bootColors.uBootB, look.bootTrim);
		this.parts.boots.visible = look.boots !== "bare";

		const shirtArt = look.topPrint?.startsWith("ink-") ? look.topPrint : null;
		this.shirt.uShirtArt.value = picture(shirtArt);
		this.shirt.uHasArt.value = shirtArt ? 1 : 0;

		this.skinMaterial.map = picture(`skin-${look.skin}`);
		setColor(skin.uTint, look.skinTint ?? "#ffffff");
		const inked = (value) => (value === "none" ? null : `ink-${value.replace("-band", "")}`);
		const wrap = (value) => (value.endsWith("-band") ? 1 : value === "sleeve" || value === "geo" ? 2 : 0);
		skin.uChestInk.value = picture(inked(look.chest));
		skin.uBackInk.value = picture(inked(look.back));
		skin.uLeftInk.value = picture(inked(look.leftArm));
		skin.uRightInk.value = picture(inked(look.rightArm));
		skin.uLegInk.value = picture(inked(look.leg));
		skin.uLeftWrap.value = wrap(look.leftArm);
		skin.uRightWrap.value = wrap(look.rightArm);
		skin.uLegWrap.value = wrap(look.leg);
		const covered = look.mask === "full" || look.mask === "open";
		skin.uScalp.value = covered ? 0 : Math.max(0, codes.scalp.indexOf(SCALP_LOOKS[look.hair]));
		skin.uStubble.value = Math.max(0, codes.stubble.indexOf(look.beard));
		if (look.beard === "long" || look.beard === "moustache") skin.uStubble.value = look.beard === "long" ? 2 : 1;
		skin.uPaint.value = codes.paint.indexOf(look.paint);
		setColor(skin.uPaintA, look.paintColor);
		skin.uPaintB.value.setRGB(0.01, 0.01, 0.012);
		setColor(skin.uHairColor, look.hairColor);

		this.eyeMaterial.map = picture(`eye-${look.eyes}`);
		this.browMaterial.color.set(look.hairColor).lerp(new THREE.Color(0x0a0604), 0.6);
		this.parts.brows.visible = !covered;

		const shape = Object.hasOwn(SCALP_LOOKS, look.hair) && look.hair !== "mohawk" ? null : look.hair;
		// Hair stays inside a full mask unless it is long enough to come out at the back.
		this.setHair("hair", covered && !["long", "dreads", "ponytail", "braid", "shaggy"].includes(shape) ? null : shape, look.hairColor);
		this.setHair("beard", covered || !["long", "moustache"].includes(look.beard) ? null : { long: "beard", moustache: "moustache" }[look.beard], look.hairColor);
	}

	setHair(slot, shape, color) {
		if (this[`${slot}Shape`] !== shape) {
			this[`${slot}Shape`] = shape;
			this.drop(slot);
			if (shape) {
				const strands = shape === "mohawk" || shape === "dreads";
				const material = new THREE.MeshPhysicalMaterial(strands ? { roughness: 0.62 } : { roughness: 0.5, map: picture(`hair-${shape}`), alphaTest: 0.42, alphaToCoverage: true, side: THREE.DoubleSide });
				extend(material, `hair${strands}`, {}, {
					color: strands ? "float weave = 0.5 + 0.5 * sin(vRest.y * 5.0 + vRest.x * 3.0); diffuseColor.rgb *= mix(0.45, 1.2, weave); raised = weave * 0.05;"
						: "diffuseColor.rgb *= 1.35; rough = mix(0.72, 0.42, dot(sampledDiffuseColor.rgb, vec3(0.333)));",
				});
				this.parts[slot] = this.mesh(strands ? strandGeometry(shape, this.name) : fittedGeometry(shape, this.name), material);
			}
		}
		// Black hair still catches some light.
		this.parts[slot]?.material.color.set(color).addScalar(0.006);
	}

	drop(slot) {
		const part = this.parts[slot];
		if (!part) return;
		part.removeFromParent();
		part.geometry.dispose();
		part.material.dispose();
		delete this.parts[slot];
	}

	/** Values are laid out as FDrawnFighter in Bridge.cpp. */
	show(v, state, seconds, staged = 0) {
		const { turns, body: { heads } } = this;
		const set = (name, turn) => turns[BONE[name]].copy(turn);
		const between = (a, b, t) => a.clone().slerp(b, t);
		const [bodyPitch, torsoPitch, torsoYaw] = [v[5], v[6], v[7]];
		const pelvis = turned(bodyPitch, 0, 0);
		const chest = pelvis.clone().multiply(turned(torsoPitch, torsoYaw, 0));
		set("root", pelvis);
		["spine05", "spine04", "spine03", "spine02", "spine01"].forEach((name, step) => set(name, between(pelvis, chest, (step + 1) / 5)));
		// The head keeps looking ahead while the back bends.
		const gaze = chest.clone().multiply(turned(-torsoPitch * 0.62, -torsoYaw * 0.7, 0));
		["neck01", "neck02", "neck03", "head"].forEach((name, step) => set(name, between(chest, gaze, (step + 1) / 4)));

		const standing = (1 - THREE.MathUtils.smoothstep(Math.abs(bodyPitch), 25, 55)) * (1 - staged);
		["L", "R"].forEach((s, side) => {
			const outward = side === 0 ? 1 : -1;
			const arm = this.arms[side];
			const shoulder = chest.clone().multiply(turned(v[8 + side], 0, v[10 + side] * outward));
			const raise = THREE.MathUtils.smoothstep(v[8 + side], 60, 160) * 22 * outward;
			set(`clavicle.${s}`, chest.clone().multiply(turned(0, 0, raise)));
			const upper = shoulder.clone().multiply(arm.upper);
			set(`shoulder01.${s}`, between(turns[BONE[`clavicle.${s}`]], upper, 0.28));
			set(`upperarm01.${s}`, upper);
			set(`upperarm02.${s}`, upper);
			const fore = shoulder.clone().multiply(turned(v[12 + side], 0, 0)).multiply(arm.fore);
			for (const name of ["lowerarm01", "lowerarm02", "wrist"]) set(`${name}.${s}`, fore);

			const open = state === STATE.grappling || state === STATE.throwing || state === STATE.down || state === STATE.pinned || state === STATE.breathing || state === STATE.inHold;
			const goal = state === STATE.striking || state === STATE.taunting || state === STATE.celebrating ? 1 : open ? 0.22 : 0.5;
			this.grip[side] += (goal - this.grip[side]) * Math.min(1, seconds * 14);
			for (let finger = 1; finger <= 5; finger++) {
				let bend = 0;
				for (let part = 1; part <= 3; part++) {
					bend += (finger === 1 ? [0.75, 0.5, 0.5] : [1.3, 1.55, 1.0])[part - 1] * this.grip[side];
					set(`finger${finger}-${part}.${s}`, fore.clone().multiply(new THREE.Quaternion().setFromAxisAngle(arm.fingers[finger - 1], bend)));
				}
			}
		});

		// Hips and legs. Standing feet are planted on the floor instead of trusting the joint angles.
		const hips = v3();
		const legs = this.legs.map((leg, side) => {
			const outward = side === 0 ? 1 : -1;
			const thigh = pelvis.clone().multiply(turned(v[14 + side], 0, v[16 + side] * outward * 0.75));
			const shin = thigh.clone().multiply(turned(v[18 + side], 0, 0));
			const hip = leg.hip.clone().applyQuaternion(pelvis);
			const knee = DOWN.clone().applyQuaternion(thigh).multiplyScalar(leg.upper).add(hip);
			const ankle = DOWN.clone().applyQuaternion(shin).multiplyScalar(leg.lower).add(knee);
			return { ...leg, thigh, shin, hip, knee, foot: ankle };
		});
		const lowest = Math.min(legs[0].foot.y, legs[1].foot.y);
		hips.y = v[4] * this.stature + (heads[0].y - 92 * this.stature) - 4 * this.stature;
		for (const leg of legs) {
			const lift = leg.foot.y - lowest;
			const flat = Math.hypot(leg.foot.x - leg.hip.x, leg.foot.z - leg.hip.z);
			const reach = Math.sqrt(Math.max(1, (leg.upper + leg.lower - 0.4) ** 2 - flat ** 2));
			if (lift < 6) hips.y += (Math.min(hips.y, reach + leg.ankle + lift - leg.hip.y) - hips.y) * standing;
			leg.lift = lift;
		}
		if (standing < 1) {
			// Lying down, the back rests on the floor whatever the build.
			const depth = 11 + (this.stature - 1) * 10;
			hips.y += (Math.max(v[4], depth) - hips.y) * (1 - standing);
		}
		legs.forEach((leg, side) => {
			const s = "LR"[side];
			let { thigh, shin } = leg;
			if (standing > 0.01) {
				const goal = leg.foot.clone().setY(leg.ankle + leg.lift - hips.y);
				const line = goal.clone().sub(leg.hip);
				const length = Math.min(line.length(), leg.upper + leg.lower - 0.05);
				line.normalize();
				const ahead = leg.knee.clone().sub(leg.hip).add(new THREE.Vector3(0, 0, 12));
				ahead.addScaledVector(line, -ahead.dot(line)).normalize();
				const cosine = THREE.MathUtils.clamp((leg.upper ** 2 + length ** 2 - leg.lower ** 2) / (2 * leg.upper * length), -1, 1);
				const knee = line.clone().multiplyScalar(cosine * leg.upper).addScaledVector(ahead, Math.sqrt(1 - cosine ** 2) * leg.upper);
				const fit = (turn, direction) => new THREE.Quaternion().setFromUnitVectors(DOWN.clone().applyQuaternion(turn), direction).multiply(turn);
				thigh = between(thigh, fit(thigh, knee.clone().normalize()), standing);
				shin = between(shin, fit(shin, line.multiplyScalar(length).sub(knee).normalize()), standing);
			}
			set(`pelvis.${s}`, pelvis);
			const upper = thigh.clone().multiply(leg.straightThigh), lower = shin.clone().multiply(leg.straightShin);
			set(`upperleg01.${s}`, between(pelvis, upper, 0.8)); set(`upperleg02.${s}`, upper);
			set(`lowerleg01.${s}`, lower); set(`lowerleg02.${s}`, lower);
			const level = turned(-Math.min(35, Math.max(0, leg.lift - 2) * 2.2), 0, 0).multiply(new THREE.Quaternion().setFromAxisAngle(new THREE.Vector3(0, 1, 0), (side === 0 ? 1 : -1) * 0.12));
			set(`foot.${s}`, between(lower, level, standing));
			set(`toe1-1.${s}`, turns[BONE[`foot.${s}`]]);
		});

		// Unreal X, Y, height to three.js, and from facing +Z to facing the simulation's forward.
		this.root.position.set(v[1], v[2], -v[0]);
		this.root.rotation.y = Math.PI - v[3];
		BONES.forEach(({ parent }, index) => {
			const bone = this.bones[index];
			if (parent < 0) { bone.position.copy(hips); bone.quaternion.copy(turns[index]); } else bone.quaternion.copy(turns[parent]).invert().multiply(turns[index]);
		});
		this.skeleton.boneTexture && (this.skeleton.boneTexture.needsUpdate = true);
	}

	/** World position of a bone, for cameras. */
	where(name) { return this.bones[BONE[name]].getWorldPosition(v3()); }

	remove() {
		this.root.removeFromParent();
		for (const [name, part] of Object.entries(this.parts)) {
			// The body shape is kept for the next time this wrestler is picked.
			if (name !== "skin" && name !== "gear") part.geometry.dispose();
			part.customDepthMaterial?.dispose();
			part.material.dispose();
		}
		this.skeleton.dispose();
	}
}
