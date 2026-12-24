// Draws the crowd sheet: ordinary people made from the wrestler models. Used by build_crowd.mjs only.
import * as THREE from "three";
import { Wrestler } from "./people.js";

export const CELL = { width: 112, height: 224, people: 24 };
const REST = [94, 0, 0, 0, 4, 4, 9, 9, 18, 18, 3, -3, 4, 4, -3, -3];
const CLAP = [94, 0, -4, 0, 48, 48, 4, 4, 88, 88, 3, -3, 4, 4, -3, -3];
const CHEER = [94, 0, 6, 0, 158, 150, 24, 30, 22, 30, 5, -5, 8, 8, -4, -4];

window.bake = () => {
	const renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true, preserveDrawingBuffer: true });
	renderer.setSize(CELL.width * CELL.people, CELL.height * 3);
	renderer.toneMapping = THREE.ACESFilmicToneMapping;
	renderer.autoClear = false;
	document.body.replaceChildren(renderer.domElement);
	const scene = new THREE.Scene();
	const key = new THREE.DirectionalLight(0xffffff, 3);
	key.position.set(120, 300, 260);
	scene.add(key, new THREE.HemisphereLight(0xdfe6ff, 0x50485a, 1.6));
	const camera = new THREE.OrthographicCamera(-58, 58, 246, -6, 1, 1000);
	camera.position.z = 400;

	let seed = 91;
	const random = () => ((seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) / 4294967296);
	const pick = (list) => list[Math.floor(random() * list.length)];
	const shirts = ["#d8d8d8", "#23252b", "#8c1c22", "#1d3f86", "#c4702a", "#4b6b3a", "#6b3f88", "#c9a63a", "#2f8a8a", "#7b7f88", "#e6e0d0", "#b14a68"];
	const pants = ["#232a3c", "#35425e", "#15161a", "#5a5348", "#2b2b30"];
	const men = ["tobin", "lumbre", "harbor", "cinder", "canonical"], women = ["mara", "ryoko"];
	const draw = [];
	for (let person = 0; person < CELL.people; person++) {
		const woman = random() < 0.4;
		const dark = random() < 0.4;
		const look = {
			...LOOKS["TOBIN VANE"], leftArm: "none", rightArm: "none", hands: "none", pads: "none", mask: "none",
			skin: woman ? pick(dark ? ["darkFemale"] : ["lightFemale", "tanFemale"]) : pick(dark ? ["darkMale", "ruggedDarkMale"] : ["lightMale", "ruggedMale", "tanMale"]), skinTint: "#f2d8c8",
			hair: pick(woman ? ["long", "bob", "ponytail", "braid", "shaggy", "afro"] : ["short01", "short02", "short04", "buzz", "bald", "messy", "afro", "fade", "dreads", "long"]),
			hairColor: pick(["#0b0807", "#2a1710", "#5a331c", "#8f5a2b", "#c9a35a", "#7d1f12"]),
			beard: woman ? "none" : pick(["none", "none", "stubble", "full", "goatee"]), paint: random() < 0.08 ? "half" : "none", paintColor: "#a01420",
			top: pick(["tee", "tee", "tee", "rashguard", woman ? "singlet" : "vest"]), topPrint: pick(["plain", "plain", "ink-tribal", "ink-skull", "ink-phoenix", "chevrons"]), topColor: pick(shirts), topTrim: pick(shirts),
			bottom: "pants", bottomPrint: "plain", bottomColor: pick(pants), bottomTrim: "#15161a", boots: "boots", bootColor: "#1a1714", bootTrim: "#8d9099",
		};
		const wrestler = new Wrestler(scene, pick(woman ? women : men), look);
		draw.push(wrestler);
	}
	const paint = () => {
		renderer.clear();
		draw.forEach((wrestler, person) => {
			for (const other of draw) other.root.visible = other === wrestler;
			[REST, CLAP, CHEER].forEach((pose, row) => {
				wrestler.show([0, 0, 0, Math.PI, ...pose], row === 2 ? 8 : 0, 1);
				wrestler.root.updateMatrixWorld(true);
				renderer.setViewport(person * CELL.width, (2 - row) * CELL.height, CELL.width, CELL.height);
				renderer.render(scene, camera);
			});
		});
	};
	paint();
	return new Promise((done) => setTimeout(() => { paint(); done(renderer.domElement.toDataURL("image/png")); }, 4000));
};
