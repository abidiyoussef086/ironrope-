// Ink, sweat, stubble, cropped hair and face paint. Uses the same coordinates as gear.glsl.
uniform sampler2D uChestInk, uBackInk, uLeftInk, uRightInk, uLegInk;
uniform int uLeftWrap, uRightWrap, uLegWrap, uScalp, uStubble, uPaint;
uniform vec3 uHairColor, uPaintA, uPaintB, uTint;

vec3 inkAt(sampler2D art, vec2 uv, float scale, vec3 r) {
	if (uv.y < 0.0 || uv.y > 1.0) return vec3(1.0);
	vec2 spread = vec2(length(dFdx(r)), length(dFdy(r))) * scale;
	return textureGrad(art, uv, vec2(spread.x, 0.0), vec2(0.0, spread.y)).rgb;
}
float within(vec2 uv) { vec2 inside = step(vec2(0.0), uv) * step(uv, vec2(1.0)); return inside.x * inside.y; }

/** Angle around a limb from "from" to "to", zero on the outer side. */
float aroundLimb(vec3 p, vec3 from, vec3 to, vec3 outward) {
	vec3 along = normalize(to - from), q = p - from;
	vec3 o = normalize(outward - along * dot(outward, along)), f = cross(along, o);
	return atan(dot(q, f), dot(q, o));
}

vec3 paintSkin(vec3 color, vec3 r, vec4 limb, inout float rough, inout float raised) {
	float side = abs(r.x);
	bool torso = limb.x < 0.12 && limb.w < 0.5;
	vec3 ink = vec3(1.0);
	if (torso && r.z > 2.0) {
		vec2 uv = vec2(0.5 + r.x / 43.0, (r.y - 115.0) / 31.0);
		if (within(uv) > 0.0) ink *= mix(vec3(1.0), inkAt(uChestInk, uv, 0.024, r), smoothstep(2.0, 5.0, r.z));
	} else if (torso) {
		vec2 uv = vec2(0.5 - r.x / 40.0, (r.y - 100.0) / 48.0);
		if (within(uv) > 0.0) ink *= mix(vec3(1.0), inkAt(uBackInk, uv, 0.022, r), smoothstep(2.0, -1.0, r.z));
	}
	if (limb.x > -0.3 && limb.w < 0.5) {
		vec3 p = vec3(side, r.yz);
		const vec3 S = vec3(20.5, 140.1, 2.2), E = vec3(37.4, 121.0, 1.9), W = vec3(50.7, 108.3, 20.7);
		float angle = limb.x < 1.0 ? aroundLimb(p, S, E, vec3(1.0, 1.0, 0.0)) : aroundLimb(p, E, W, vec3(1.0, 1.0, 0.0));
		if (r.x < 0.0) angle = -angle;
		bool wrap = r.x > 0.0 ? uLeftWrap > 0 : uRightWrap > 0;
		bool full = r.x > 0.0 ? uLeftWrap > 1 : uRightWrap > 1;
		vec2 uv = wrap ? vec2(angle / 6.2832 + 0.5, full ? (1.86 - limb.x) / 2.0 : (0.7 - limb.x) / 0.42) : vec2(0.5 + angle / 2.5, (0.80 - limb.x) / 0.78);
		float shown = wrap ? step(full ? -0.06 : 0.28, limb.x) * step(limb.x, full ? 1.84 : 0.7) : within(uv);
		if (wrap && !full) uv.y = uv.y * 0.21 + 0.42;
		if (shown > 0.0) ink *= r.x > 0.0 ? inkAt(uLeftInk, uv, 0.03, r) : inkAt(uRightInk, uv, 0.03, r);
	}
	if (limb.y > 0.3) {
		vec3 p = vec3(side, r.yz);
		float angle = aroundLimb(p, vec3(10.5, 90.0, 1.0), vec3(17.2, 29.3, 1.5), vec3(1.0, 0.0, 0.35)) * sign(r.x);
		vec2 uv = uLegWrap > 0 ? vec2(angle / 6.2832 + 0.5, (1.8 - limb.y) / 1.7) : vec2(0.5 + angle / 2.4, (0.78 - limb.y) / 0.62);
		if (r.x < 0.0 && within(uv) > 0.0) ink *= inkAt(uLegInk, uv, 0.024, r);
	}
	// Ink sits under the skin: never pure black, and softened toward green-blue.
	color *= uTint;
	color *= mix(vec3(0.10, 0.12, 0.14), vec3(1.0), ink);

	if (limb.w > 0.5) {
		float grain = gearNoise(r * 9.0), fine = gearNoise(r * 21.0);
		// Hairline: across the forehead, down past the temples, behind the ears to the nape.
		float line = r.z > 11.5 ? 170.3 - side * 0.12 : r.z > 6.5 ? mix(163.5, 170.0, smoothstep(6.5, 11.5, r.z + max(0.0, side - 5.0) * -0.6)) : r.z > 3.0 ? 162.0 : 156.5;
		float scalp = smoothstep(-0.5, 0.7, r.y - line + (grain - 0.5) * 0.8);
		if (uScalp == 1) color = mix(color, color * 0.55 + uHairColor * 0.18, scalp * 0.75 * mix(0.75, 1.0, fine)); // Shaved
		if (uScalp == 2) { color = mix(color, uHairColor * mix(0.65, 1.15, fine), scalp * 0.93); raised += scalp * fine * 0.05; rough = mix(rough, 0.8, scalp); } // Buzz cut
		if (uScalp == 3) { // Fade: full on top, thinning down the sides
			float full = scalp * smoothstep(160.0, 169.0, r.y + (fine - 0.5) * 2.0);
			color = mix(color, uHairColor * mix(0.65, 1.15, fine), full * 0.95); raised += full * fine * 0.06; rough = mix(rough, 0.8, full);
		}
		if (uScalp == 4) { // Cornrows
			float row = abs(fract(r.x * 0.62 + 0.5) * 2.0 - 1.0), twist = 0.5 + 0.5 * sin((r.z - r.y * 0.8) * 3.4 + row * 2.6);
			float braid = scalp * smoothstep(0.82, 0.62, row);
			color = mix(mix(color, color * 0.6, scalp * 0.5), uHairColor * mix(0.4, 1.25, twist * (1.0 - row)), braid);
			raised += braid * (0.10 * (1.0 - row) + 0.05 * twist); rough = mix(rough, 0.7, braid);
		}
		if (uStubble > 0 && r.z > 4.0) {
			float jaw = smoothstep(159.6, 158.0, r.y - max(0.0, side - 3.0) * 0.72 + (grain - 0.5) * 0.7) * smoothstep(150.5, 152.6, r.y + (13.0 - r.z) * 0.12);
			float lip = step(length((vec2(side, r.y) - vec2(0.0, 157.0)) / vec2(2.7, 0.9)), 1.0);
			float cheek = smoothstep(4.0, 6.5, r.z);
			float beard = jaw * cheek * (1.0 - lip);
			if (uStubble == 3) beard *= smoothstep(3.9, 3.3, side); // Goatee
			float density = uStubble == 1 ? 0.42 : 0.90;
			color = mix(color, uHairColor * mix(0.6, 1.1, fine), beard * density * mix(0.6, 1.0, fine)); rough = mix(rough, 0.75, beard * density);
			raised += beard * fine * (uStubble == 1 ? 0.01 : 0.06);
		}
		if (uPaint > 0 && r.z > 5.0) {
			float smear = (grain - 0.5) * 0.9; vec3 paintColor = uPaintA; float on = 0.0;
			if (uPaint == 1) on = smoothstep(2.5, 1.9, abs(r.y - 164.4 + smear)); // Band across the eyes
			if (uPaint == 2) { on = step(0.0, r.x + smear * 0.3) * step(151.0, r.y); } // Half face
			if (uPaint == 3) { // Skull
				on = step(152.0, r.y); paintColor = uPaintA;
				float hollow = max(step(length((vec2(side, r.y) - vec2(3.3, 164.0)) / vec2(2.7, 2.3)), 1.0), step(length((vec2(side, r.y) - vec2(0.0, 160.4)) / vec2(1.6, 1.1)), 1.0));
				hollow = max(hollow, step(abs(r.y - 157.0), 1.9) * step(side, 5.6) * step(0.72, fract(side * 0.75)));
				hollow = max(hollow, step(abs(r.y - 157.0), 0.28) * step(side, 6.0));
				paintColor = mix(uPaintA, uPaintB, hollow);
			}
			if (uPaint == 4) on = step(abs(side - 3.4 + (r.y - 164.0) * 0.06), 0.75 * smoothstep(154.0, 162.0, r.y)) * step(r.y, 172.0); // Bars through the eyes
			color = mix(color, paintColor, on * 0.92); rough = mix(rough, 0.55, on);
		}
	}
	return color;
}
