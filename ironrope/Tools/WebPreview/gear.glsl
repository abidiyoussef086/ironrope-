// Clothing, ink and hair stubble, all placed by position on one shared rest pose, so every body wears them the same way.
// "r" is centimeters on that pose: x toward the wrestler's left, y up, z forward.
// "limb" is x: along the arm (0 shoulder, 1 elbow, 2 wrist), y: along the leg (0 hip, 1 knee, 2 ankle), z: hollows, w: head.
uniform int uTop, uBottom, uBoots, uPads, uHands, uMask, uTopPrint, uBottomPrint;
uniform vec3 uTopA, uTopB, uBottomA, uBottomB, uMaskA, uMaskB, uPadColor;

float gearHash(vec3 p) { p = fract(p * 0.3183099 + 0.1) * 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float gearNoise(vec3 p) {
	vec3 c = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
	return mix(mix(mix(gearHash(c), gearHash(c + vec3(1,0,0)), f.x), mix(gearHash(c + vec3(0,1,0)), gearHash(c + vec3(1,1,0)), f.x), f.y),
		mix(mix(gearHash(c + vec3(0,0,1)), gearHash(c + vec3(1,0,1)), f.x), mix(gearHash(c + vec3(0,1,1)), gearHash(c + vec3(1,1,1)), f.x), f.y), f.z);
}

const int NONE = 0, STRETCH = 1, COTTON = 2, LEATHER = 3, TAPE = 4;
struct Gear { int cloth; float thick; float loose; vec3 color; };

float legAngle(vec3 r) { return atan(r.z - 3.0, abs(r.x) - mix(17.0, 11.0, smoothstep(30.0, 90.0, r.y))); }

/** Returns how much of the second color shows, 0 or 1. */
float printAt(int kind, vec3 r, float around, float up) {
	float wobble = gearNoise(r * 0.22) * 2.0 - 1.0;
	if (kind == 1) { // Flames
		float tongue = abs(fract(around * 1.1 + sin(up * 0.16) * 0.12) * 2.0 - 1.0);
		float small = abs(fract(around * 2.3 + 0.3 + sin(up * 0.21) * 0.1) * 2.0 - 1.0);
		return step(up, 4.0 + pow(tongue, 1.7) * 30.0 + pow(small, 2.0) * 11.0);
	}
	if (kind == 2) return step(abs(around), 0.42); // Side stripe
	if (kind == 3) { // Bolt down each side
		float zig = (abs(fract(up / 17.0) * 2.0 - 1.0) - 0.5) * 0.9;
		return step(abs(around - zig), 0.24);
	}
	if (kind == 4) return step(0.18, sin(r.y * 0.62 + wobble * 2.4 + abs(r.x) * 0.3) * 0.7 + wobble * 0.5); // Tiger
	if (kind == 5) return step(0.52, gearNoise(vec3(r.xy * 0.17, r.z * 0.17)) * 0.65 + gearNoise(r * 0.4 + 7.0) * 0.35); // Camouflage
	if (kind == 6) return step(0.0, r.x); // Halves
	if (kind == 7) return step(0.5, fract((r.y + abs(r.x) * 0.8) / 9.0)); // Chevrons
	return 0.0;
}

Gear gearAt(vec3 r, vec4 limb) {
	Gear none = Gear(NONE, 0.0, 0.0, vec3(0.0));
	float side = abs(r.x), arm = limb.x, leg = limb.y;
	bool onHead = limb.w > 0.5, onArm = arm > -0.6, front = r.z > 3.0;

	if (onHead) {
		if (uMask == 0) return none;
		vec2 p = vec2(side, r.y);
		bool face = r.z > 9.0;
		float eyeRing = face ? length((mat2(0.97, 0.24, -0.24, 0.97) * (p - vec2(3.35, 164.2))) / vec2(2.75, 1.55)) : 9.0;
		float mouthRing = face ? length((p - vec2(0.0, 157.05)) / vec2(3.9, 1.95)) : 9.0;
		if (eyeRing < 1.0) return none;
		if (uMask == 2) { // Eye mask
			float brim = 164.6 + side * 0.28;
			float reach = 3.4 + side * 0.22 - 1.5 * smoothstep(2.4, 0.0, side);
			if (r.y > brim + reach || r.y < brim - reach || r.z < 5.0) return none;
			return Gear(LEATHER, 0.28, 0.0, eyeRing < 1.35 ? uMaskB : uMaskA);
		}
		if (uMask == 3) { // Half mask, chin bare
			if (r.y < 161.2 - side * 0.16 && r.z > 2.0 + side * 0.4) return none;
			if (r.y < 152.5) return none;
		}
		if (r.y < 150.5 + r.z * 0.10) return none;
		if (mouthRing < 1.0) return none;
		float flare = 0.5 + 0.5 * cos(atan(r.y - 164.2, side - 3.35) * 5.0);
		bool trim = eyeRing < 1.42 + flare * 0.75 || mouthRing < 1.38;
		trim = trim || (side < 0.9 + max(0.0, r.y - 167.0) * 0.42 && r.y > 165.5) || (face && r.y < 157.0 && side > 5.0 + (157.0 - r.y) * -0.4);
		float laces = r.z < 0.0 && side < 1.7 ? step(0.45, fract((r.y + side * 0.8) * 0.62)) : 0.0;
		return Gear(STRETCH, 0.34, 1.0, laces > 0.0 ? vec3(0.02) : trim ? uMaskB : uMaskA);
	}

	if (onArm) {
		// Hands and wrists first, then pads, then sleeves.
		if (uHands == 1 && arm > 1.68 && arm < 2.02) return Gear(TAPE, 0.24, 0.0, vec3(0.86, 0.84, 0.79));
		if (uHands == 2 && arm > 1.62 && arm < 2.62) return Gear(LEATHER, 0.2, 0.0, uPadColor);
		if (uHands == 3 && arm > 1.14 && arm < 2.02) return Gear(STRETCH, 0.22, 0.2, mix(uPadColor, uBottomB, step(abs(arm - 1.2), 0.035) + step(abs(arm - 1.96), 0.035)));
		if (uHands == 4 && arm > 1.7 && arm < 1.98) return Gear(LEATHER, 0.35, 0.0, uPadColor);
		if ((uPads == 2 || uPads == 3) && arm > 0.76 && arm < 1.2)
			return Gear(LEATHER, 0.35 + 0.55 * smoothstep(0.24, 0.0, abs(arm - 0.98)), 0.3, uPadColor);
		// Sleeveless tops end at an armhole, handled with the body below.
		float sleeve = uTop == 2 ? 0.52 : uTop == 3 ? 1.86 : -9.0;
		if (arm < sleeve) {
			float show = uTop == 3 ? printAt(uTopPrint, r, arm * 1.2 - 1.2, 46.0 - arm * 26.0) : uTopPrint >= 4 ? printAt(uTopPrint, r, 1.0, 40.0) : 0.0;
			if (sleeve - arm < 0.045 && uTop != 3) show = 1.0;
			return Gear(uTop == 3 ? STRETCH : COTTON, uTop == 3 ? 0.24 : 0.85, uTop == 3 ? 0.25 : 0.85, mix(uTopA, uTopB, show));
		}
		if (arm > 0.35) return none;
	}

	// Knee pads sit over tights.
	if ((uPads == 1 || uPads == 3) && leg > 0.80 && leg < 1.24) {
		float bulge = smoothstep(0.24, 0.0, abs(leg - 1.02));
		float ridge = r.z > 5.0 ? 0.35 * smoothstep(0.55, 0.8, bulge) : 0.0;
		return Gear(LEATHER, 0.5 + bulge * (r.z > 4.0 ? 1.0 : 0.25) + ridge, 0.4, uPadColor);
	}

	// Tops
	bool top = false;
	if (r.y > 99.0 && uTop > 0) {
		float hem = uTop == 4 ? 121.5 - side * 0.05 : uTop == 5 ? 97.0 : uTop == 1 || uTop == 6 ? 90.0 : 99.0;
		float neck = front ? 143.5 - 6.5 * smoothstep(9.0, 0.0, side) : 147.0;
		if (uTop == 2 || uTop == 3) neck = front ? 148.5 - 3.0 * smoothstep(7.5, 0.0, side) : 150.5;
		top = r.y > hem && r.y < neck;
		if (uTop == 1 || uTop == 6 || uTop == 7 || uTop == 4) { // Straps
			float inner = uTop == 6 ? 9.5 : uTop == 4 ? 8.0 : 6.5, scoop = front ? (uTop == 6 ? 122.0 : uTop == 4 ? 133.0 : 131.0) : (uTop == 6 ? 118.0 : 132.0);
			top = r.y > hem && r.y < 149.5 && !(side < inner && r.y > scoop + side * side * 0.05);
			if (uTop == 7) top = r.y > hem && r.y < 149.0 && side > (front ? 4.0 + (r.y - 100.0) * 0.06 : -1.0);
		}
		if (uTop == 5) top = r.y > hem && r.y < 149.0 && side > (front ? 6.0 : -1.0);
		bool sleeved = uTop == 2 || uTop == 3;
		float armhole = r.y > 126.0 ? 15.3 + (148.0 - r.y) * 0.13 : 26.0;
		if (!sleeved) top = top && side < armhole;
		if (sleeved && arm > 0.0) top = false;
	}
	if (top) {
		bool snug = uTop == 1 || uTop == 3 || uTop == 4 || uTop == 6;
		float show = printAt(uTopPrint, r, (side - 13.5) * 0.12, r.y - 99.0);
		if (uTop == 5 || uTop == 7) show = max(show, front && side < 9.0 - (uTop == 7 ? 2.2 : 0.0) ? 1.0 : 0.0);
		return Gear(snug ? STRETCH : uTop == 5 || uTop == 7 ? LEATHER : COTTON, snug ? 0.3 : 0.85, snug ? 0.45 : 0.85, mix(uTopA, uTopB, show));
	}

	// Belt line and below
	float waist = 100.5 - (front ? 1.5 * smoothstep(12.0, 0.0, side) : 0.0);
	bool singlet = (uTop == 1 || uTop == 6);
	if (r.y < (singlet ? 104.0 : waist) && !onArm) {
		float end = uBottom == 1 ? 0.0 : uBottom == 2 ? 0.52 : uBottom == 3 ? 1.95 : uBottom == 4 ? 1.02 : uBottom == 5 ? 2.0 : 1.95;
		bool covered = uBottom == 1 ? r.y > 80.5 + side * 0.62 + (r.z > 0.0 ? 0.0 : -1.8) || (side < 2.4 && r.y > 79.6) : leg < end;
		if (covered) {
			bool baggy = uBottom == 4 || uBottom == 5;
			float around = legAngle(r) * 1.0;
			float show = printAt(uBottomPrint, r, around, r.y - (uBottom == 1 ? 78.0 : uBottom == 2 ? 58.0 : 12.0));
			bool belt = !singlet && r.y > waist - (baggy ? 3.4 : 1.7);
			if (belt) show = 1.0;
			if (uBottom == 1 && side > 5.0 && r.y < (r.z > 0.0 ? 82.0 : 80.2) + side * 0.62) show = 1.0;
			if (uBottom == 2 && leg > end - 0.05) show = 1.0;
			vec3 tint = mix(uBottomA, uBottomB, show);
			if (belt && baggy) { tint = front && side < 3.2 ? vec3(0.75, 0.7, 0.55) : vec3(0.025); }
			float flare = uBottom == 5 ? 0.8 + 0.9 * smoothstep(0.7, 1.8, leg) : uBottom == 4 ? 1.1 + 0.5 * leg : 0.25;
			return Gear(belt && baggy ? LEATHER : baggy ? COTTON : STRETCH, belt ? max(flare, 0.45) + (baggy ? 0.25 : 0.0) : flare, baggy ? 1.0 : 0.75, tint);
		}
	}
	// Tall boot shafts and kick pads
	if (uBoots == 2 && leg > 1.14 && leg < 2.1) {
		return Gear(LEATHER, 0.55 + (r.z > 3.0 ? 0.35 : 0.0), 0.5, r.z > 3.4 ? uBottomB : uPadColor);
	}
	return none;
}

/** The cloth layer continues a little under its cut edges, so they stay clean. */
Gear shellAt(vec3 r, vec4 limb) {
	Gear gear = gearAt(r, limb);
	if (gear.cloth == NONE) {
		gear.thick = 0.26;
		gear.loose = limb.w > 0.5 ? (uMask == 2 ? 0.0 : 0.6) : limb.x > 0.3 ? 0.1 : r.y > 100.0 ? 0.3 : 0.45;
	}
	return gear;
}
