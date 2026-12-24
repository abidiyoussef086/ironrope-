#!/usr/bin/env python3
"""Bakes the wrestler bodies, hair and skins used by the browser version into people/.

Only needed when a body or hairstyle is added; the baked files are part of the project.
Needs numpy and Pillow, plus two free downloads (see people/LICENSES.md):
  python3 build_people.py <makehuman checkout>/makehuman/data <folder holding the unpacked asset packs>
"""
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image

DATA, PACKS = Path(sys.argv[1]), Path(sys.argv[2])
OUT = Path(__file__).parent / "people"
SYSTEM = PACKS / "system"

# Muscle and weight: 0.5 is average, 1 is the maximum. "shape" lists extra sculpting targets.
SCOWL = {"expression/units/caucasian/eyebrows-left-down": 0.45, "expression/units/caucasian/eyebrows-right-down": 0.45,
         "expression/units/caucasian/eye-left-slit": 0.35, "expression/units/caucasian/eye-right-slit": 0.35}
BODIES = {
    "canonical": dict(sex="male", muscle=0.9, weight=0.6, height=0.5, race="caucasian"),
    "mara": dict(sex="female", muscle=0.8, weight=0.5, height=0.52, race="african", shape={
        "torso/torso-vshape-incr": 0.35, "chin/chin-width-decr": 0.6, "head/head-oval": 0.5, "neck/neck-scale-horiz-decr": 0.35}),
    "tobin": dict(sex="male", muscle=1.0, weight=0.72, height=0.56, race="caucasian", shape={
        **SCOWL, "chin/chin-width-incr": 0.7, "chin/chin-prominent-incr": 0.5, "head/head-rectangular": 0.6, "nose/nose-volume-incr": 0.4,
        "neck/neck-scale-horiz-incr": 0.5, "torso/torso-muscle-pectoral-incr": 0.5, "torso/torso-vshape-incr": 0.5}),
    "lumbre": dict(sex="male", muscle=1.0, weight=0.42, height=0.52, race="caucasian", shape={
        **SCOWL, "torso/torso-vshape-incr": 0.8, "torso/torso-muscle-dorsi-incr": 0.5, "stomach/stomach-tone-incr": 0.8}),
    "harbor": dict(sex="male", muscle=1.0, weight=0.98, height=0.6, race="african", shape={
        **SCOWL, "chin/chin-width-incr": 0.8, "head/head-fat-incr": 0.4, "neck/neck-scale-horiz-incr": 0.8,
        "torso/torso-scale-horiz-incr": 0.35, "torso/torso-muscle-pectoral-incr": 0.5}),
    "ryoko": dict(sex="female", muscle=0.85, weight=0.55, height=0.66, race="asian", shape={
        "torso/torso-vshape-incr": 0.35, "head/head-oval": 0.4, "neck/neck-scale-horiz-decr": 0.25}),
    "cinder": dict(sex="male", muscle=1.0, weight=0.55, height=0.6, race="caucasian", shape={
        **SCOWL, "torso/torso-vshape-incr": 0.7, "torso/torso-muscle-pectoral-incr": 0.4, "stomach/stomach-tone-incr": 0.6, "head/head-diamond": 0.5}),
}

HAIR = {
    "short01": SYSTEM / "hair/short01", "short02": SYSTEM / "hair/short02", "short03": SYSTEM / "hair/short03", "short04": SYSTEM / "hair/short04",
    "afro": SYSTEM / "hair/afro01", "bob": SYSTEM / "hair/bob01", "long": SYSTEM / "hair/long01",
    "ponytail": SYSTEM / "hair/ponytail01", "braid": SYSTEM / "hair/braid01",
    "spikes": PACKS / "hair01/hair/culturalibre_hair_05", "messy": PACKS / "hair01/hair/cortu_short_messy_hair",
    "shaggy": PACKS / "hair01/hair/cortu_shaggy_green_hair",
    "beard": PACKS / "bodyparts05/clothes/rehmanpolanski_beard_viking", "moustache": PACKS / "bodyparts05/clothes/rehmanpolanski_moustache_viking",
    "brows": SYSTEM / "eyebrows/eyebrow001", "browsThick": SYSTEM / "eyebrows/eyebrow009", "lashes": SYSTEM / "eyelashes/eyelashes01",
    "eyes": SYSTEM / "eyes/high-poly", "boots": PACKS / "shoes01/clothes/culturalibre_hero_boots_3",
}
SKINS = {
    "lightMale": "young_caucasian_male", "ruggedMale": "middleage_caucasian_male", "darkMale": "young_african_male", "ruggedDarkMale": "middleage_african_male",
    "tanMale": "young_asian_male", "lightFemale": "young_caucasian_female", "darkFemale": "young_african_female", "tanFemale": "young_asian_female",
}
# Face, toe and breast bones are folded into the bone they hang from.
KEPT_BONES = ["root", "spine05", "spine04", "spine03", "spine02", "spine01", "neck01", "neck02", "neck03", "head"] + [
    f"{name}.{side}" for side in "LR" for name in
    ["clavicle", "shoulder01", "upperarm01", "upperarm02", "lowerarm01", "lowerarm02", "wrist"]
    + [f"finger{finger}-{part}" for finger in range(1, 6) for part in range(1, 4)]
    + ["pelvis", "upperleg01", "upperleg02", "lowerleg01", "lowerleg02", "foot", "toe1-1"]]


def read_obj(path, only=None):
    points, uvs, faces, group = [], [], [], None
    for line in open(path, encoding="utf8", errors="replace"):
        part = line.split()
        if not part:
            continue
        if part[0] == "v":
            points.append([float(value) for value in part[1:4]])
        elif part[0] == "vt":
            uvs.append([float(value) for value in part[1:3]])
        elif part[0] == "g":
            group = part[1]
        elif part[0] == "f" and (only is None or group == only):
            corners = [tuple(int(value) - 1 for value in corner.split("/")[:2]) for corner in part[1:]]
            faces += [(corners[0], corners[i], corners[i + 1]) for i in range(1, len(corners) - 1)]
    corners = {}
    index = [corners.setdefault(corner, len(corners)) for face in faces for corner in face]
    return np.array(points), np.array([corner[0] for corner in corners]), np.array([uvs[corner[1]] for corner in corners]), np.array(index)


BASE, BODY_OF, BODY_UV, BODY_INDEX = read_obj(DATA / "3dobjs/base.obj", "body")


def add_target(points, name, amount):
    if amount <= 0:
        return
    for line in open(DATA / f"targets/{name}.target"):
        if line[0] != "#" and line.strip():
            vertex, *move = line.split()
            points[int(vertex)] += np.array([float(value) for value in move]) * amount


def split(value, low, middle, high):
    """Shares a 0 to 1 slider between its neighboring targets."""
    return {low: max(0, 1 - 2 * value), middle: 1 - abs(2 * value - 1), high: max(0, 2 * value - 1)}


def sculpt(sex, muscle, weight, height, race, shape={}):
    points = BASE.copy()
    add_target(points, f"macrodetails/{race}-{sex}-young", 1)
    for muscles, m in split(muscle, "minmuscle", "averagemuscle", "maxmuscle").items():
        for weights, w in split(weight, "minweight", "averageweight", "maxweight").items():
            body = f"{sex}-young-{muscles}-{weights}"
            add_target(points, f"macrodetails/universal-{body}", m * w)
            add_target(points, f"macrodetails/proportions/{body}-idealproportions", m * w * 0.7)
            for heights, h in split(height, "minheight", None, "maxheight").items():
                if heights:
                    add_target(points, f"macrodetails/height/{body}-{heights}", m * w * h)
    for name, amount in shape.items():
        add_target(points, name, amount)
    if sex == "female":
        round_bust(points)
    return points


def round_bust(points):
    """Evens out the bust so snug tops sit on it cleanly."""
    near = {}
    corners = BODY_OF[BODY_INDEX].reshape(-1, 3)
    for face in corners:
        for a, b in ((0, 1), (1, 2), (2, 0)):
            near.setdefault(face[a], set()).add(face[b])
            near.setdefault(face[b], set()).add(face[a])
    joints = json.load(open(DATA / "rigs/default.mhskel"))["joints"]
    for side in "LR":
        tip = points[joints[f"breast.{side}____tail"]].mean(axis=0)
        reach = np.linalg.norm(points - tip, axis=1)
        area = [vertex for vertex in near if reach[vertex] < 0.9]
        blend = {vertex: 1 - (reach[vertex] / 0.9) ** 2 for vertex in area}
        for _ in range(450):
            moved = {vertex: points[list(near[vertex])].mean(axis=0) for vertex in area}
            for vertex in area:
                points[vertex] += (moved[vertex] - points[vertex]) * blend[vertex]


chunks, offset = [], 0


def store(array, kind):
    """Adds an array to people.bin and returns where it is."""
    global offset
    data = np.ascontiguousarray(array, dtype=kind).tobytes()
    data += b"\0" * (-len(data) % 4)
    chunks.append(data)
    entry = {"at": offset, "count": int(np.size(array)), "type": kind}
    offset += len(data)
    return entry


def read_weights(bones):
    weights = np.zeros((len(BASE), len(KEPT_BONES)))
    for bone, pairs in json.load(open(DATA / "rigs/default_weights.mhw"))["weights"].items():
        while bone not in KEPT_BONES:
            bone = {"toe": "toe1-1." + bone[-1]}.get(bone[:3]) or bones[bone]["parent"]
        for vertex, weight in pairs:
            weights[vertex, KEPT_BONES.index(bone)] += weight
    best = np.argsort(-weights, axis=1)[:, :4]
    amounts = np.take_along_axis(weights, best, axis=1)
    amounts[amounts.sum(axis=1) == 0, 0] = 1
    return best, np.round(amounts / amounts.sum(axis=1, keepdims=True) * 255)


def read_fitted(folder):
    """Hair, eyes and boots: each vertex hangs from three body vertices, so one mesh fits every body."""
    path = next(folder.glob("*.mhclo"))
    scale, vertices, reading = {}, [], False
    for line in open(path, encoding="utf8", errors="replace"):
        part = line.split()
        if not part or line[0] == "#":
            continue
        if part[0] in ("x_scale", "y_scale", "z_scale"):
            scale[part[0][0]] = [int(part[1]), int(part[2]), float(part[3])]
        elif part[0] == "verts":
            reading = True
        elif reading and part[0].lstrip("-").isdigit():
            if len(part) == 1:
                vertices.append([int(part[0])] * 3 + [1, 0, 0, 0, 0, 0])
            else:
                vertices.append([int(value) for value in part[:3]] + [float(value) for value in part[3:9]])
        elif part[0] == "delete_verts":
            break
    vertices = np.array(vertices)
    _, of, uv, index = read_obj(next(folder.glob("*.obj")))
    return {"refs": store(vertices[:, :3], "u2"), "shares": store(vertices[:, 3:6], "f4"), "offsets": store(vertices[:, 6:9], "f4"),
            "scale": [scale.get(axis) for axis in "xyz"], "of": store(of, "u2"), "uv": store(uv, "f4"), "index": store(index, "u2")}


def save_image(source, name, side, gray=False, quality=74):
    image = Image.open(source)
    image = image.convert("RGBA" if gray or image.mode in ("RGBA", "LA", "P") else "RGB")
    image.thumbnail((side, side), Image.LANCZOS)
    if gray:
        pixels = np.asarray(image).astype(float)
        light = pixels[..., :3] @ [0.3, 0.59, 0.11]
        seen = light[pixels[..., 3] > 128]
        light = np.clip(light * 150 / max(1, np.percentile(seen, 70)), 0, 255)
        image = Image.fromarray(np.dstack([light, light, light, pixels[..., 3]]).astype("uint8"))
    image.save(OUT / f"{name}.webp", quality=quality, alpha_quality=70, method=6)


rig = json.load(open(DATA / "rigs/default.mhskel"))
bones = []
for name in KEPT_BONES:
    parent = rig["bones"][name]["parent"]
    while parent and parent not in KEPT_BONES:
        parent = rig["bones"][parent]["parent"]
    bones.append({"name": name, "parent": KEPT_BONES.index(parent) if parent else -1,
                  "head": rig["joints"][rig["bones"][name]["head"]], "tail": rig["joints"][rig["bones"][name]["tail"]]})

OUT.mkdir(exist_ok=True)
skin_index, skin_weight = read_weights(rig["bones"])
people = {
    "bones": bones,
    "skinIndex": store(skin_index, "u1"), "skinWeight": store(skin_weight, "u1"),
    "body": {"of": store(BODY_OF, "u2"), "uv": store(BODY_UV, "f4"), "index": store(BODY_INDEX, "u2")},
    # Hundredths of a centimeter, measured from between the feet.
    "bodies": {},
    "parts": {name: read_fitted(folder) for name, folder in HAIR.items()},
}
for name, recipe in BODIES.items():
    points = sculpt(**recipe) * 10
    points[:, 1] -= points[np.unique(BODY_OF), 1].min()
    people["bodies"][name] = store(np.round(points * 100), "i2")
    print(name, "height", round(points[np.unique(BODY_OF), 1].max()), "cm")

(OUT / "people.bin").write_bytes(b"".join(chunks))
(OUT / "people.json").write_text(json.dumps(people, separators=(",", ":")))
for name, folder in SKINS.items():
    save_image(next((SYSTEM / "skins" / folder).glob("*.png")), f"skin-{name}", 1536)
for name, folder in HAIR.items():
    if name not in ("eyes", "boots"):
        save_image(next(file for file in sorted(folder.glob("*.png")) if "normal" not in file.name), f"hair-{name}", 512 if name in ("afro", "short01", "short04", "beard", "brows", "browsThick", "lashes") else 768, gray=True)
for color in ("brown", "grey", "blue", "green", "ice"):
    save_image(SYSTEM / f"eyes/materials/{color}_eye.png", f"eye-{color}", 256)
