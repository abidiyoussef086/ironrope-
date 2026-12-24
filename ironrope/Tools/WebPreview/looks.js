// Every choice a wrestler can wear. The order in "codes" matches the numbers used in gear.glsl and skin.glsl.
export const codes = {
	top: ["none", "singlet", "tee", "rashguard", "crop", "vest", "overalls", "harness"],
	bottom: ["", "trunks", "shorts", "tights", "baggy", "pants"],
	print: ["plain", "flames", "stripe", "bolt", "tiger", "camo", "halves", "chevrons"],
	boots: ["bare", "boots", "kickpads"],
	pads: ["none", "knees", "elbows", "all"],
	hands: ["none", "tape", "gloves", "sleeves", "cuffs"],
	mask: ["none", "full", "eyes", "open"],
	scalp: ["bald", "shaved", "buzz", "fade", "cornrows"],
	stubble: ["none", "stubble", "full", "goatee"],
	paint: ["none", "band", "half", "skull", "bars"],
};

/** What the scalp itself shows. A mohawk grows out of shaved sides. */
export const SCALP_LOOKS = { bald: "bald", shaved: "shaved", buzz: "buzz", fade: "fade", cornrows: "cornrows", mohawk: "shaved" };

const HAIR_COLORS = ["#0b0807", "#2a1710", "#5a331c", "#8f5a2b", "#d9b36a", "#e9e2d0", "#7d1f12", "#c11f3a", "#1f4fd1", "#17a673", "#7a2bd1", "#ff5aa8"];
const GEAR_COLORS = ["#0c0c10", "#f1efe8", "#8d9099", "#a01420", "#e2321f", "#f0761a", "#f3b61f", "#1f8f4a", "#0f9ea3", "#1d56c9", "#131f5e", "#6a24b0", "#e0409a", "#5b3a22"];
const emblems = [["tribal", "Tribal blades"], ["phoenix", "Phoenix"], ["serpent", "Sea serpent"], ["skull", "Skull and roses"], ["wings", "Torch wings"]];
const wraps = [["sleeve", "Full sleeve, waves"], ["geo", "Full sleeve, bands"], ["geo-band", "Arm band"]];
const none = ["none", "None"];
const prints = [["plain", "Plain"], ["flames", "Flames"], ["stripe", "Side stripe"], ["bolt", "Bolt"], ["tiger", "Tiger"], ["camo", "Camouflage"], ["halves", "Two halves"], ["chevrons", "Chevrons"]];

const choice = (field, label, options, when) => ({ field, label, options, when });
const color = (field, label, colors, when) => ({ field, label, colors, when });
const isMan = (_, wrestler) => !wrestler.woman;

export const GROUPS = [
	{ name: "Hair", view: "head", rows: [
		choice("hair", "Haircut", [["bald", "Bald"], ["shaved", "Shaved"], ["buzz", "Buzz cut"], ["fade", "Fade"], ["cornrows", "Cornrows"], ["short01", "Side part"], ["short02", "Short crop"], ["short03", "Swept"], ["short04", "Slicked"],
			["spikes", "Spikes"], ["messy", "Messy"], ["mohawk", "Mohawk"], ["afro", "Afro"], ["dreads", "Dreadlocks"], ["bob", "Bob"], ["shaggy", "Shaggy"], ["long", "Long"], ["ponytail", "Ponytail"], ["braid", "Braid"]]),
		color("hairColor", "Hair color", HAIR_COLORS),
		choice("beard", "Beard", [none, ["stubble", "Stubble"], ["goatee", "Goatee"], ["moustache", "Moustache"], ["full", "Full beard"], ["long", "Long beard"]], isMan),
	] },
	{ name: "Face", view: "head", rows: [
		choice("mask", "Mask", [none, ["full", "Full mask"], ["open", "Open chin"], ["eyes", "Eye mask"]]),
		color("maskColor", "Mask color", GEAR_COLORS, (look) => look.mask !== "none"),
		color("maskTrim", "Mask trim", GEAR_COLORS, (look) => look.mask !== "none"),
		choice("paint", "Face paint", [none, ["band", "Eye band"], ["half", "Half face"], ["bars", "Eye bars"], ["skull", "Skull"]]),
		color("paintColor", "Paint color", GEAR_COLORS, (look) => look.paint !== "none"),
		choice("eyes", "Eyes", [["brown", "Brown"], ["grey", "Gray"], ["blue", "Blue"], ["green", "Green"], ["ice", "Ice"]]),
	] },
	{ name: "Top", view: "chest", rows: [
		choice("top", "Top", (wrestler) => [...(wrestler.woman ? [] : [["none", "Bare chest"]]), ["singlet", "Singlet"], ["tee", "T-shirt"], ["rashguard", "Long sleeve"], ...(wrestler.woman ? [["crop", "Crop top"]] : [["vest", "Vest"], ["harness", "Open vest"], ["overalls", "Low singlet"]])]),
		choice("topPrint", "Print", [...prints, ...emblems.map(([key, name]) => [`ink-${key}`, name])], (look) => look.top !== "none"),
		color("topColor", "Color", GEAR_COLORS, (look) => look.top !== "none"),
		color("topTrim", "Second color", GEAR_COLORS, (look) => look.top !== "none"),
	] },
	{ name: "Bottoms", view: "legs", rows: [
		choice("bottom", "Bottoms", [["trunks", "Trunks"], ["shorts", "Shorts"], ["tights", "Tights"], ["baggy", "Baggy shorts"], ["pants", "Pants"]]),
		choice("bottomPrint", "Print", prints),
		color("bottomColor", "Color", GEAR_COLORS),
		color("bottomTrim", "Second color", GEAR_COLORS),
	] },
	{ name: "Boots and pads", view: "legs", rows: [
		choice("boots", "Boots", [["boots", "Laced boots"], ["kickpads", "Boots and kick pads"], ["bare", "Barefoot"]]),
		color("bootColor", "Boot color", GEAR_COLORS, (look) => look.boots !== "bare"),
		color("bootTrim", "Laces and trim", GEAR_COLORS, (look) => look.boots !== "bare"),
		choice("pads", "Pads", [none, ["knees", "Knee pads"], ["elbows", "Elbow pads"], ["all", "Knee and elbow pads"]]),
		choice("hands", "Hands", [none, ["tape", "Wrist tape"], ["cuffs", "Wrist cuffs"], ["gloves", "Fingerless gloves"], ["sleeves", "Arm sleeves"]]),
		color("padColor", "Pad color", GEAR_COLORS),
	] },
	{ name: "Tattoos", view: "chest", rows: [
		choice("chest", "Chest", [none, ...emblems]),
		{ ...choice("back", "Back", [none, ["wings", "Torch wings"], ...emblems.filter(([key]) => key !== "wings")]), view: "back" },
		{ ...choice("leftArm", "Left arm", [none, ...emblems, ...wraps]), view: "left" },
		{ ...choice("rightArm", "Right arm", [none, ...emblems, ...wraps]), view: "right" },
		{ ...choice("leg", "Right leg", [none, ...emblems, ["sleeve", "Full leg, waves"], ["geo", "Full leg, bands"]]), view: "legs" },
	] },
];

export const optionsOf = (row, wrestler) => (row.colors ?? (typeof row.options === "function" ? row.options(wrestler) : row.options).map(([key]) => key));
export const nameOf = (row, value, wrestler) => (typeof row.options === "function" ? row.options(wrestler) : row.options).find(([key]) => key === value)?.[1] ?? "None";
export const isShown = (row, look, wrestler) => !row.when || row.when(look, wrestler);

/** Keeps only fields and values that still exist, so an old or damaged save can't break a wrestler. */
export function cleanLook(saved, original, wrestler) {
	const look = { ...original };
	for (const row of GROUPS.flatMap((group) => group.rows)) {
		if (optionsOf(row, wrestler).includes(saved?.[row.field])) look[row.field] = saved[row.field];
	}
	return look;
}

export function randomLook(look, wrestler) {
	const next = { ...look };
	const pick = (list) => list[Math.floor(Math.random() * list.length)];
	const rare = new Set(["mask", "paint", "chest", "back", "leftArm", "rightArm", "leg"]);
	for (const row of GROUPS.flatMap((group) => group.rows)) {
		const options = optionsOf(row, wrestler);
		if (row.field === "eyes" || !isShown(row, next, wrestler)) continue;
		next[row.field] = rare.has(row.field) && Math.random() < 0.6 ? "none" : pick(options);
	}
	return next;
}
