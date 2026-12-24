// Menus, input, HUD and the 60-per-second loop. Follows MatchGameMode, MatchPlayerController and MatchHud.
import { gameBytes, loadGame } from "./game.js";
import { GROUPS, cleanLook, isShown, nameOf, optionsOf, randomLook } from "./looks.js";
import { QUALITY_NAMES, Stage } from "./scene.js";
import soundWorklet from "./sound.worklet.js";

const { promotions, wrestlers } = GAME_CONFIG;
const TICK = 1 / 60;

// These follow the order of the C++ enums.
const CUE = { strike: 0, throw: 1, knockdown: 2, reversal: 3, holdStart: 4, pinCount: 5, bell: 6, finalBell: 7, menuMove: 8, menuConfirm: 9 };
const STATE = { pinning: 11, pinned: 12, applyingHold: 13, inHold: 14 };
const HOLD_NAMES = ["Undertow Choke", "Crossbar Armlock", "Anchor Leglock", "High Tide Stretch"];
const FINISH_TEXT = ["", "by pinfall", "by submission", "by ring out", "Double ring out", "Time limit reached"];

const game = loadGame();
const element = (id) => document.getElementById(id);
const stage = new Stage(element("view"));

let screen = "player";
let picks = [0, 1];
let companyIndex = 0;
let excitement = 0;
let freeze = 0;
let unsimulated = 0;
let calloutSeconds = 0;
let paused = true;
let lastFrame = 0;
let stillUntil = performance.now() + 4000;

const company = () => promotions[companyIndex];
const excite = (strength) => { excitement = Math.max(excitement, strength); };

// Looks: what each wrestler wears, saved in this browser.

const SAVE_KEY = "ironrope-looks";
const looks = (() => {
	let saved = {};
	try { saved = JSON.parse(localStorage.getItem(SAVE_KEY)) ?? {}; } catch { /* Sandboxed pages have no storage. */ }
	return Object.fromEntries(wrestlers.map(({ Name }) => [Name, cleanLook(saved[Name], LOOKS[Name], LOOKS[Name])]));
})();
const edit = { side: 0, group: 0, row: 0, part: "body", turn: 0, goal: 0 };

const editedName = () => wrestlers[picks[edit.side]].Name;
const shownRows = () => GROUPS[edit.group].rows.filter((row) => isShown(row, looks[editedName()], LOOKS[editedName()]));
const dressUp = (side) => stage.setWrestler(side, looks[wrestlers[picks[side]].Name]);

function saveLooks() {
	try { localStorage.setItem(SAVE_KEY, JSON.stringify(looks)); } catch { /* The look still lasts until the page closes. */ }
}

function changeLook(look) {
	looks[editedName()] = look;
	dressUp(edit.side);
	saveLooks();
	drawEditor();
}

/** Turns the camera to the part being changed. */
function lookAtRow() {
	const view = shownRows()[edit.row]?.view ?? GROUPS[edit.group].view;
	edit.part = { back: "chest", left: "chest", right: "chest" }[view] ?? view;
	edit.goal = { back: Math.PI, left: 1.05, right: -1.05 }[view] ?? (view === "legs" ? -0.35 : 0.25);
}

function openEditor() {
	edit.side = screen === "player" ? 0 : 1;
	edit.from = screen;
	edit.group = edit.row = edit.turn = 0;
	screen = "edit";
	cue("menuConfirm");
	refreshCards();
	drawEditor();
	lookAtRow();
}

function closeEditor() {
	screen = edit.from;
	cue("menuConfirm");
	refreshCards();
}

function changeGroup(step) {
	edit.group = (edit.group + step + GROUPS.length) % GROUPS.length;
	edit.row = 0;
	cue("menuMove");
	drawEditor();
	lookAtRow();
}

function changeRow(step) {
	const count = shownRows().length;
	edit.row = (edit.row + step + count) % count;
	cue("menuMove");
	drawEditor();
	lookAtRow();
}

function changeOption(step) {
	const name = editedName(), row = shownRows()[edit.row];
	const options = optionsOf(row, LOOKS[name]);
	const now = options.indexOf(looks[name][row.field]);
	cue("menuMove");
	changeLook({ ...looks[name], [row.field]: options[(Math.max(0, now) + step + options.length) % options.length] });
}

const EDIT_KEYS = {
	ArrowUp: () => changeRow(-1), ArrowDown: () => changeRow(1), ArrowLeft: () => changeOption(-1), ArrowRight: () => changeOption(1),
	Tab: () => changeGroup(1), KeyR: () => { cue("menuConfirm"); changeLook(randomLook(looks[editedName()], LOOKS[editedName()])); },
	Backspace: () => { cue("menuConfirm"); changeLook({ ...LOOKS[editedName()] }); }, Enter: closeEditor, Escape: closeEditor, KeyC: closeEditor,
};

function drawEditor() {
	const name = editedName(), look = looks[name];
	const button = (className, text, action, label) => {
		const made = document.createElement("button");
		made.className = className;
		made.textContent = text;
		if (label) made.setAttribute("aria-label", label);
		made.onclick = action;
		return made;
	};
	element("edit-name").textContent = name;
	element("edit-tabs").replaceChildren(...GROUPS.map((group, index) => button(index === edit.group ? "active" : "", group.name, () => changeGroup(index - edit.group))));
	element("edit-rows").replaceChildren(...shownRows().map((row, index) => {
		const line = document.createElement("div");
		line.className = `row${index === edit.row ? " active" : ""}`;
		const label = document.createElement("span");
		label.textContent = row.label;
		const act = (step) => () => { edit.row = index; changeOption(step); lookAtRow(); };
		if (row.colors) {
			const swatches = document.createElement("div");
			swatches.className = "swatches";
			swatches.append(...row.colors.map((color) => {
				const swatch = button(color === look[row.field] ? "picked" : "", "", () => { edit.row = index; cue("menuMove"); changeLook({ ...looks[name], [row.field]: color }); lookAtRow(); }, `${row.label} ${color}`);
				swatch.style.background = color;
				return swatch;
			}));
			line.append(label, swatches);
		} else {
			const value = document.createElement("b");
			value.textContent = nameOf(row, look[row.field], LOOKS[name]);
			line.append(label, button("step", "‹", act(-1), `Previous ${row.label}`), value, button("step", "›", act(1), `Next ${row.label}`));
		}
		return line;
	}));
}

// Drag to turn the wrestler around.
let dragging = false;
element("view").addEventListener("pointerdown", () => { dragging = screen === "edit"; });
addEventListener("pointerup", () => { dragging = false; });
addEventListener("pointermove", (event) => {
	if (dragging) edit.turn = edit.goal = edit.goal + event.movementX * 0.011;
});

// Sound

let audio = null;
let speaker = null;
let volume = null;
let muted = false;

async function startSound() {
	if (audio) return audio.resume();
	try {
		audio = new AudioContext();
		volume = audio.createGain();
		volume.gain.value = muted ? 0 : 1;
		volume.connect(audio.destination);
		const output = await makeSpeaker();
		output.connect(volume);
	} catch (error) {
		console.warn("Playing without sound:", error);
	}
}

async function makeSpeaker() {
	try {
		await audio.audioWorklet.addModule(`data:text/javascript,${encodeURIComponent(soundWorklet)}`);
		const node = new AudioWorkletNode(audio, "arena-sound", { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { bytes: gameBytes } });
		speaker = (message) => node.port.postMessage(message);
		return node;
	} catch {
		// Sandboxed pages may refuse audio threads. This older way runs on the page's own thread.
		const synth = loadGame();
		synth.audioStart(audio.sampleRate);
		const node = audio.createScriptProcessor(1024, 0, 2);
		let loudness = 0;
		speaker = (message) => {
			if (message.cue !== undefined) synth.audioCue(message.cue);
			else loudness = message.excitement;
		};
		node.onaudioprocess = ({ outputBuffer }) => {
			const start = synth.audioRender(1024, loudness);
			const mix = new Float32Array(synth.memory.buffer, start, 2048);
			const [left, right] = [outputBuffer.getChannelData(0), outputBuffer.getChannelData(1)];
			for (let i = 0; i < 1024; i++) {
				left[i] = mix[i * 2];
				right[i] = mix[i * 2 + 1];
			}
		};
		return node;
	}
}

const cue = (name) => speaker?.({ cue: CUE[name] });

// Match flow

function resetMatch() {
	picks.forEach((pick, fighter) => {
		const { Speed, Power, Endurance } = wrestlers[pick];
		game.setStats(fighter, Speed, Power, Endurance);
	});
	const { bRingOutEnabled, RingOutCount, bFallsCountAnywhere, TimeLimitMinutes } = company();
	game.startMatch((Math.random() * 2 ** 32) >>> 0, bRingOutEnabled ? 1 : 0, RingOutCount, bFallsCountAnywhere ? 1 : 0, TimeLimitMinutes);
	unsimulated = freeze = excitement = 0;
	stage.dress(company());
	callout("");
	refreshCards();
}

function startMatch() {
	screen = "match";
	resetMatch();
	cue("bell");
	excite(0.6);
	callout(company().Name, 2.5);
}

function openSelect() {
	screen = "player";
	cue("menuMove");
	resetMatch();
}

function confirm() {
	if (screen === "player") {
		screen = "opponent";
		cue("menuConfirm");
		refreshCards();
	} else {
		startMatch();
	}
}

function changeWrestler(direction) {
	const side = screen === "player" ? 0 : 1;
	do {
		picks[side] = (picks[side] + direction + wrestlers.length) % wrestlers.length;
	} while (picks[side] === picks[1 - side]);
	dressUp(side);
	cue("menuMove");
	refreshCards();
}

function nextCompany() {
	companyIndex = (companyIndex + 1) % promotions.length;
	if (screen === "match") return startMatch();
	resetMatch();
	cue("menuMove");
}

function changeQuality() {
	stage.setQuality((stage.quality + 1) % QUALITY_NAMES.length);
	callout(`Graphics: ${QUALITY_NAMES[stage.quality].toLowerCase()}`, 1.5);
}

/** Lowers the graphics when most recent frames ran under 35 frames per second. */
let slowFrames = 0;
let watchedFrames = 0;
function watchSpeed(seconds) {
	watchedFrames++;
	if (seconds > 1 / 35) slowFrames++;
	if (watchedFrames < 70) return;
	if (slowFrames > 50 && stage.quality > 0) {
		stage.setQuality(stage.quality - 1);
		callout(`Graphics lowered to ${QUALITY_NAMES[stage.quality].toLowerCase()}`, 1.5);
	}
	slowFrames = watchedFrames = 0;
}

function toggleMute() {
	muted = !muted;
	if (volume) volume.gain.value = muted ? 0 : 1;
	callout(muted ? "Sound off" : "Sound on", 1);
}

function impact(seconds, shake, crowd) {
	freeze = Math.max(freeze, seconds);
	stage.shake(shake);
	excite(crowd);
}

const COMBAT_EVENTS = [
	() => { cue("strike"); impact(0.05, 3, 0.15); },
	() => { cue("throw"); impact(0.10, 11, 0.6); },
	() => { cue("reversal"); impact(0.08, 4, 0.5); callout("Reversal!", 0.9); },
	() => { cue("knockdown"); excite(0.4); },
	() => { cue("holdStart"); },
	() => { excite(0.7); callout("Escaped!", 0.9); },
	() => { excite(0.8); },
	(fighter) => { if (fighter === 0) callout("Out of stamina: hold Space", 1); },
];
const MATCH_EVENTS = {
	2: (_, count) => { cue("pinCount"); excite(0.3 * count); callout(`${count}!`, 0.9); },
	3: (_, reason) => { if (reason === 1) { impact(0, 4, 0.9); callout("Kick out!", 0.9); } },
	6: (_, count) => { callout(`Ring out count: ${count}`, 0.9); },
	7: () => { cue("finalBell"); excite(1); },
};

// Input

const held = new Set();
let pressed = 0;
const PRESS_BITS = { KeyA: 2, KeyS: 3, KeyT: 4, KeyZ: 5, KeyX: 6, Space: 7 };
const USED_KEYS = new Set([...Object.keys(PRESS_BITS), "ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", "Tab", "Enter", "Backspace", "Escape", "KeyG", "KeyM", "KeyC", "KeyR"]);

function stepMatch() {
	const x = held.has("ArrowUp") - held.has("ArrowDown");
	const y = held.has("ArrowRight") - held.has("ArrowLeft");
	const buttons = pressed | (held.has("KeyZ") ? 1 : 0) | (held.has("Space") ? 2 : 0);
	pressed = 0;
	const count = game.step(x, y, buttons);
	const events = new Int32Array(game.memory.buffer, game.events(), count * 4);
	for (let i = 0; i < count; i++) {
		const [kind, type, fighter, value] = events.subarray(i * 4, i * 4 + 4);
		(kind === 0 ? COMBAT_EVENTS : MATCH_EVENTS)[type]?.(fighter, value);
	}
}

function pressMenuKey(code) {
	if (screen === "edit" && code in EDIT_KEYS) {
		EDIT_KEYS[code]();
		return true;
	}
	if (code === "Tab") nextCompany();
	else if (code === "KeyG") changeQuality();
	else if (code === "KeyM") toggleMute();
	else if (code === "Enter") confirm();
	else if (code === "Backspace" || code === "Escape") openSelect();
	else if (screen === "edit") return false;
	else if (screen !== "match") {
		if (code === "ArrowLeft") changeWrestler(-1);
		else if (code === "ArrowRight") changeWrestler(1);
		else if (code === "KeyS") confirm();
		else if (code === "KeyC") openEditor();
		else if (code === "KeyX" && screen === "opponent") openSelect();
	} else {
		return false;
	}
	return true;
}

function resume() {
	paused = false;
	document.body.classList.remove("paused");
	startSound();
}

function pause() {
	paused = true;
	held.clear();
	pressed = 0;
	document.body.classList.add("paused");
	audio?.suspend();
}

// Keys follow their printed letter, so A, Z and the rest work on AZERTY keyboards too.
const keyOf = (event) => /^[a-z]$/i.test(event.key) ? `Key${event.key.toUpperCase()}` : event.code;

addEventListener("keydown", (event) => {
	const code = keyOf(event);
	if (!USED_KEYS.has(code) || event.ctrlKey || event.metaKey || event.altKey) return;
	event.preventDefault();
	if (event.repeat) return;
	if (paused) return resume();
	if (pressMenuKey(code)) return;
	held.add(code);
	if (code in PRESS_BITS) pressed |= 1 << PRESS_BITS[code];
});
addEventListener("keyup", (event) => held.delete(keyOf(event)));
addEventListener("pointerdown", () => { if (paused) resume(); });
addEventListener("blur", pause);
addEventListener("resize", () => { stage.resize(); stillUntil = performance.now() + 500; });

// HUD

function callout(text, seconds = 0) {
	calloutSeconds = seconds;
	const box = element("callout");
	box.textContent = text;
	box.classList.remove("pop");
	void box.offsetWidth;
	if (text) box.classList.add("pop");
}

const css = ([r, g, b]) => `rgb(${[r, g, b].map((value) => Math.round(255 * Math.min(1, value) ** (1 / 2.2))).join(" ")})`;

function refreshCards() {
	document.body.dataset.screen = screen;
	document.body.style.setProperty("--company", css(company().PrimaryColor));
	element("company").textContent = company().Name;
	element("venue").textContent = company().Venue;
	element("prompt").textContent = screen === "player" ? "Choose your wrestler" : "Choose your opponent";
	element("select-keys").innerHTML = screen === "player"
		? "<kbd>←</kbd><kbd class='pair'>→</kbd> Change <kbd>Enter</kbd> Confirm <kbd>C</kbd> Change look <kbd>Tab</kbd> Company <kbd>G</kbd> Graphics <kbd>M</kbd> Mute"
		: "<kbd>←</kbd><kbd class='pair'>→</kbd> Change <kbd>Enter</kbd> Start match <kbd>C</kbd> Change look <kbd>X</kbd> Back <kbd>Tab</kbd> Company";
	picks.forEach((pick, side) => {
		const look = wrestlers[pick];
		const card = element(`card${side}`);
		card.classList.toggle("active", (side === 0) === (screen === "player"));
		card.querySelector("h2").textContent = look.Name;
		card.querySelector("p").textContent = look.Style;
		card.querySelectorAll("i").forEach((bar, stat) => {
			bar.style.width = `${(([look.Speed, look.Power, look.Endurance][stat] - 0.75) / 0.45) * 100}%`;
		});
		const panel = element(`fighter${side}`);
		panel.querySelector("h2").textContent = look.Name;
		panel.style.setProperty("--trim", css(look.TrimColor));
	});
}

function setGauge(title, hint, fill, isHold) {
	element("gauge").hidden = false;
	element("gauge").classList.toggle("hold", isHold);
	element("gauge-title").textContent = title;
	element("gauge-hint").textContent = hint;
	element("gauge-fill").style.width = `${Math.min(1, fill) * 100}%`;
}

const clock = () => {
	const seconds = Math.floor(game.ticks() / 60);
	return `${Math.floor(seconds / 60)}:${String(seconds % 60).padStart(2, "0")}`;
};

function drawHud() {
	if (screen !== "match") return;
	element("clock").textContent = clock();
	for (let side = 0; side < 2; side++) {
		const panel = element(`fighter${side}`);
		panel.querySelector(".health i").style.width = `${game.health(side) * 100}%`;
		panel.querySelector(".stamina i").style.width = `${game.stamina(side) * 100}%`;
		panel.classList.toggle("fired", game.firedUp(side) === 1);
	}

	element("gauge").hidden = true;
	const finished = game.finished() === 1;
	if (!finished) {
		for (let side = 0; side < 2; side++) {
			const state = game.state(side);
			if (state === STATE.pinned) setGauge("Pinned", side === 0 ? "Tap Space to kick out" : "They kick out when this fills", game.kickOut(), false);
			if (state === STATE.inHold) setGauge(HOLD_NAMES[game.hold()], side === 0 ? "Tap Space to escape" : "They tap out when this fills", game.holdTension(), true);
		}
	}
	element("match-keys").hidden = finished;
	element("cover-keys").hidden = finished || !game.canCover();

	const result = element("result");
	if (result.hidden === finished) {
		result.hidden = !finished;
		const winner = game.winner();
		element("winner").textContent = winner < 0 ? "Draw" : `${wrestlers[picks[winner]].Name} wins`;
		element("finish").textContent = `${FINISH_TEXT[game.finish()]}, ${clock()}`;
	}
}

// Main loop

function frame(now) {
	requestAnimationFrame(frame);
	const seconds = Math.min(0.1, (now - lastFrame) / 1000);
	lastFrame = now;
	// The start screen only needs a still picture.
	if (paused && now > stillUntil) return;

	if (!paused) watchSpeed(seconds);
	calloutSeconds -= seconds;
	if (calloutSeconds <= 0) element("callout").textContent = "";
	excitement -= excitement * Math.min(1, seconds * 0.7);
	speaker?.({ excitement });

	const playing = screen === "match";
	if (playing && !paused) {
		if (freeze > 0) {
			freeze -= seconds;
		} else {
			unsimulated += seconds;
			while (unsimulated >= TICK && freeze <= 0) {
				unsimulated -= TICK;
				stepMatch();
			}
		}
	}

	const start = game.draw(playing ? Math.min(1, unsimulated / TICK) : 1, freeze > 0 ? 0 : seconds, playing ? 0 : 1);
	const drawn = new Float32Array(game.memory.buffer, start, 40);
	const states = playing ? [game.state(0), game.state(1)] : [0, 0];
	const onGround = states.some((state) => state === STATE.pinning || state === STATE.applyingHold);
	edit.turn += (edit.goal - edit.turn) * Math.min(1, seconds * 6);
	stage.render(drawn, states, screen === "edit" ? "edit" : !playing ? "lineup" : onGround || game.finished() ? "close" : "wide", excitement, seconds, edit, game.hold());
	drawHud();
}

picks.forEach((_, side) => dressUp(side));
resetMatch();
for (const [id, code] of [["edit-random", "KeyR"], ["edit-reset", "Backspace"], ["edit-done", "Enter"]]) element(id).onclick = EDIT_KEYS[code];
for (const side of [0, 1]) element(`card${side}`).querySelector("button").onclick = openEditor;
requestAnimationFrame(frame);
