"""Builds the prototype's materials in /Game/Generated. Safe to run again after editing a shader.

Run inside the editor (Output Log, switch "Cmd" to "Python"):
    exec(open(unreal.Paths.project_dir() + "Tools/Unreal/build_materials.py").read())
or from the command line, as shown in README.md.

Each surface is one HLSL snippet in a Custom node. All detail is procedural, so there are no textures.
"""

import unreal

FOLDER = "/Game/Generated"

NOISE = """
float NoiseHash(float3 P)
{
    P = frac(P * 0.3183099 + 0.1) * 17.0;
    return frac(P.x * P.y * P.z * (P.x + P.y + P.z));
}

float Noise(float3 P)
{
    float3 Cell = floor(P);
    float3 F = frac(P);
    F = F * F * (3.0 - 2.0 * F);
    return lerp(
        lerp(lerp(NoiseHash(Cell), NoiseHash(Cell + float3(1, 0, 0)), F.x),
             lerp(NoiseHash(Cell + float3(0, 1, 0)), NoiseHash(Cell + float3(1, 1, 0)), F.x), F.y),
        lerp(lerp(NoiseHash(Cell + float3(0, 0, 1)), NoiseHash(Cell + float3(1, 0, 1)), F.x),
             lerp(NoiseHash(Cell + float3(0, 1, 1)), NoiseHash(Cell + float3(1, 1, 1)), F.x), F.y), F.z);
}
"""

# Each snippet returns base color or emissive in RGB and roughness in A.
SKIN = """
// Patchy sweat: broad wet areas broken up by fine beads.
float Broad = Noise(Position * 0.09);
float Beads = Noise(Position * 1.7);
float Wet = saturate(Broad * 1.3 - 0.25) * lerp(0.7, 1.0, Beads);
float3 Tint = Color.rgb * lerp(0.86, 1.08, Noise(Position * 0.35));
return float4(Tint * lerp(1.0, 0.82, Wet), lerp(0.58, 0.20, Wet));
"""

CANVAS = """
// Woven cloth with worn patches and a painted ring at the center.
float2 Thread = sin(Position.xy * 4.2);
float Weave = 0.92 + 0.08 * Thread.x * Thread.y;
float Scuff = Noise(float3(Position.xy * 0.018, 3.0)) * 0.6 + Noise(float3(Position.xy * 0.11, 9.0)) * 0.4;
float Radius = length(Position.xy);
float Angle = atan2(Position.y, Position.x);
float Ring = smoothstep(3.0, 0.0, abs(Radius - 128.0) - 9.0);
float Spokes = smoothstep(0.25, 0.32, cos(Angle * 8.0)) * smoothstep(3.0, 0.0, abs(Radius - 98.0) - 12.0);
float Paint = saturate(max(Ring, Spokes)) * smoothstep(0.15, 0.45, Scuff);
float3 Cloth = Color.rgb * Weave * lerp(0.74, 1.05, Scuff);
return float4(lerp(Cloth, Accent.rgb * 0.6, Paint), lerp(0.90, 0.68, Paint));
"""

LED = """
// Pixel grid with bright bands sweeping along the panel.
float Along = Position.y + Position.x;
float Sweep = 0.55 + 0.45 * sin(Along * 0.012 - Time * 2.4);
float2 Grid = abs(frac(float2(Along, Position.z) / 5.0) - 0.5);
float Pixels = lerp(0.45, 1.0, smoothstep(0.5, 0.36, max(Grid.x, Grid.y)));
return float4(Color.rgb * Sweep * Pixels * Brightness, 0.35);
"""

CROWD = """
// Dark clothing with a few bright shirts, so the stands read as people.
float3 Hue = saturate(abs(frac(Random * 7.13 + float3(0.0, 0.667, 0.333)) * 6.0 - 3.0) - 1.0);
float Bright = step(0.72, frac(Random * 41.7));
return float4(lerp(Color.rgb, Hue * 0.35, (0.25 + 0.6 * Bright) * ShirtColors), 0.85);
"""

CROWD_MOTION = """
// Everyone sways a little; excitement makes them jump, each on their own beat.
float Phase = Random * 6.2831;
float Sway = sin(Time * 1.3 + Phase) * 1.5;
float Jump = abs(sin(Time * (5.0 + Random * 2.5) + Phase)) * 26.0 * Excitement;
return float3(Sway, Sway * 0.5, Jump);
"""

library = unreal.MaterialEditingLibrary
Property = unreal.MaterialProperty
Output = unreal.CustomMaterialOutputType


def node(material, node_class, **properties):
    expression = library.create_material_expression(material, node_class)
    for name, value in properties.items():
        expression.set_editor_property(name, value)
    return expression


def color(material, name, value=(1.0, 1.0, 1.0)):
    return node(material, unreal.MaterialExpressionVectorParameter,
                parameter_name=name, default_value=unreal.LinearColor(*value, 1.0))


def number(material, name, value):
    return node(material, unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)


def shader(material, code, output_type, inputs, helpers=""):
    custom_inputs = []
    for name in inputs:
        custom_input = unreal.CustomInput()
        custom_input.set_editor_property("input_name", name)
        custom_inputs.append(custom_input)
    custom = node(material, unreal.MaterialExpressionCustom, code=code, preamble=helpers,
                  output_type=output_type, inputs=custom_inputs)
    for name, source in inputs.items():
        connect(source, custom, name)
    return custom


def connect(source, target, input_name):
    if not library.connect_material_expressions(source, "", target, input_name):
        raise RuntimeError(f"Could not connect input '{input_name}'")


def output(source, material_property):
    if not library.connect_material_property(source, "", material_property):
        raise RuntimeError(f"Could not connect {material_property}")


def split_output(material, source, rgb_property):
    """Sends RGB to one property and A to roughness."""
    rgb = node(material, unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    alpha = node(material, unreal.MaterialExpressionComponentMask, r=False, g=False, b=False, a=True)
    connect(source, rgb, "")
    connect(source, alpha, "")
    output(rgb, rgb_property)
    output(alpha, Property.MP_ROUGHNESS)


def skin(material):
    position = node(material, unreal.MaterialExpressionLocalPosition)
    split_output(material, shader(material, SKIN, Output.CMOT_FLOAT4, {
        "Position": position, "Color": color(material, "Color")}, NOISE), Property.MP_BASE_COLOR)


def canvas(material):
    position = node(material, unreal.MaterialExpressionWorldPosition)
    split_output(material, shader(material, CANVAS, Output.CMOT_FLOAT4, {
        "Position": position, "Color": color(material, "Color"), "Accent": color(material, "Accent")}, NOISE), Property.MP_BASE_COLOR)


def gloss(material):
    output(color(material, "Color"), Property.MP_BASE_COLOR)
    output(number(material, "Roughness", 0.32), Property.MP_ROUGHNESS)
    output(number(material, "Metallic", 0.0), Property.MP_METALLIC)


def led(material):
    split_output(material, shader(material, LED, Output.CMOT_FLOAT4, {
        "Position": node(material, unreal.MaterialExpressionWorldPosition),
        "Time": node(material, unreal.MaterialExpressionTime),
        "Color": color(material, "Color"),
        "Brightness": number(material, "Brightness", 900.0)}), Property.MP_EMISSIVE_COLOR)


def crowd(material):
    library.set_base_material_usage(material, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    random = node(material, unreal.MaterialExpressionPerInstanceRandom)
    split_output(material, shader(material, CROWD, Output.CMOT_FLOAT4, {
        "Color": color(material, "Color"), "Random": random,
        "ShirtColors": number(material, "ShirtColors", 1.0)}), Property.MP_BASE_COLOR)
    output(shader(material, CROWD_MOTION, Output.CMOT_FLOAT3, {
        "Random": random,
        "Time": node(material, unreal.MaterialExpressionTime),
        "Excitement": number(material, "Excitement", 0.0)}), Property.MP_WORLD_POSITION_OFFSET)


def build(name, fill):
    path = f"{FOLDER}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        material = unreal.EditorAssetLibrary.load_asset(path)
        library.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    fill(material)
    errors = library.recompile_material(material)
    if errors:
        raise RuntimeError(f"{name} did not compile: {list(errors)}")
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"Built {path}")


for material_name, fill_function in {
    "M_Skin": skin,
    "M_Canvas": canvas,
    "M_Gloss": gloss,
    "M_Led": led,
    "M_Crowd": crowd,
}.items():
    build(material_name, fill_function)
