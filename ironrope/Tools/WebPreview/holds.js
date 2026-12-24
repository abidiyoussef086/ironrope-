// Places both wrestlers together for pins and holds, so bodies meet instead of floating apart. Only changes what is drawn.
const PINNING = 11, PINNED = 12, APPLYING = 13;

/** Values in the order FWrestlerPose has them. Pairs are left, right. */
const pose = ({ pelvis, body = 0, torso = 0, yaw = 0, arm = [12, 12], spread = [14, 14], elbow = [25, 25], leg = [0, 0], open = [8, 8], knee = [-6, -6] }) =>
	[pelvis, body, torso, yaw, ...arm, ...spread, ...elbow, ...leg, ...open, ...knee];

// "ahead" and "right" put the attacker beside the opponent, along the way the opponent faces. "turn" is the attacker's facing next to it.
const PIN = {
	ahead: -36, right: 46, turn: -90,
	attacker: pose({ pelvis: 30, body: -76, torso: -6, arm: [95, 95], spread: [38, 38], elbow: [28, 28], leg: [6, -14], open: [16, 16], knee: [-20, -8] }),
	victim: pose({ pelvis: 15, body: 88, arm: [10, 10], spread: [62, 62], leg: [42, 2], knee: [-62, -4] }),
};
const HOLDS = [
	{ // Rear choke
		ahead: -31, right: 0, turn: 0, strain: [0, 2],
		attacker: pose({ pelvis: 21, body: 14, torso: -14, arm: [60, 52], spread: [2, 2], elbow: [116, 128], leg: [68, 68], open: [30, 30], knee: [-42, -42] }),
		victim: pose({ pelvis: 13, body: 16, torso: -2, arm: [72, 72], spread: [10, 10], elbow: [100, 100], leg: [68, 78], knee: [-34, -58] }),
	},
	{ // Arm bar
		ahead: -48, right: 68, turn: -90, strain: [3, 1],
		attacker: pose({ pelvis: 15, body: 48, torso: -8, arm: [22, 22], spread: [-8, -8], elbow: [62, 62], leg: [48, 48], open: [12, 12], knee: [-16, -16] }),
		victim: pose({ pelvis: 15, body: 88, arm: [30, 50], spread: [30, 74], elbow: [90, 4], leg: [46, 30], knee: [-80, -50] }),
	},
	{ // Leg lock
		ahead: 98, right: 14, turn: 180, strain: [3, 2],
		attacker: pose({ pelvis: 15, body: 38, torso: -10, arm: [36, 36], spread: [-8, -8], elbow: [62, 62], leg: [52, 52], open: [16, 16], knee: [-30, -30] }),
		victim: pose({ pelvis: 16, body: 70, torso: -8, arm: [20, 20], spread: [48, 48], elbow: [40, 40], leg: [40, 46], open: [16, 6], knee: [-70, -4] }),
	},
	{ // Back stretch
		ahead: 2, right: 0, turn: 180, strain: [3, 3],
		attacker: pose({ pelvis: 50, body: 0, torso: 8, arm: [38, 38], spread: [12, 12], elbow: [62, 62], leg: [62, 62], open: [30, 30], knee: [-84, -84] }),
		victim: pose({ pelvis: 17, body: -84, torso: 26, arm: [120, 120], spread: [30, 30], elbow: [40, 40], leg: [-14, -14], open: [16, 16], knee: [-88, -88] }),
	},
];

export class Pairing {
	constructor() { this.amount = 0; this.pair = null; this.time = 0; }

	/** Returns the drawn values for both wrestlers, and how staged they are from 0 to 1. */
	apply(drawn, states, hold, seconds) {
		this.time += seconds;
		const attacker = states.findIndex((state) => state === PINNING || state === APPLYING);
		if (attacker >= 0) this.pair = { attacker, move: states[attacker] === PINNING ? PIN : HOLDS[hold] };
		this.amount = Math.min(1, Math.max(0, this.amount + (attacker >= 0 ? seconds : -seconds) * 4.5));
		const both = [drawn.slice(0, 20), drawn.slice(20, 40)];
		if (this.amount === 0 || !this.pair) return both;

		const { move } = this.pair, mix = this.amount * this.amount * (3 - 2 * this.amount);
		const holder = both[this.pair.attacker], other = both[1 - this.pair.attacker];
		const [cos, sin] = [Math.cos(other[3]), Math.sin(other[3])];
		const goals = [
			[other[0] + cos * move.ahead - sin * move.right, other[1] + sin * move.ahead + cos * move.right, other[2], other[3] + move.turn * Math.PI / 180, ...move.attacker],
			[...other.slice(0, 4), ...move.victim],
		];
		const pull = Math.sin(this.time * 11) + Math.sin(this.time * 4.3) * 0.6;
		goals.forEach((goal, index) => { goal[6] += pull * (move.strain?.[index] ?? 0.6); });
		[holder, other].forEach((values, index) => values.forEach((value, k) => {
			const gap = k === 3 ? Math.atan2(Math.sin(goals[index][3] - value), Math.cos(goals[index][3] - value)) : goals[index][k] - value;
			values[k] = value + gap * mix;
		}));
		return both;
	}
}
