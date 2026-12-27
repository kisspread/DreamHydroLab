"""Author only the HydroLab Workshop water material in the plugin mount."""

from pathlib import Path
import unreal as u

folder = "/DreamHydroLab/Water"
name = "M_HydroMapRiver"
path = folder + "/" + name
assets = u.EditorAssetLibrary
editor = u.MaterialEditingLibrary
prop = u.MaterialProperty
ty = u.CustomMaterialOutputType
shader_path = Path(__file__).resolve().parents[1] / "Authoring" / "Shader" / "MapRiver.hlsl"
optics = shader_path.read_text(encoding="utf-8")
wave = """
float2 uv=float2(.5+Chart.y*Grid.y,Chart.x*Grid.x+Grid.z);
float4 v=Texture2DSampleLevel(HydroFlow,HydroFlowSampler,uv,0);
float phase=Motion.y-.52*Clock;
float churn=clamp((v.x+.4*abs(v.y))*.55,0.,1.35);
float h=v.w+churn*(.036*sin(7*phase+1.2*sin(4*Chart.y+Clock))+.018*cos(10*phase-5.6*Chart.y));
float limit=min(.16,.18*max(Section.x,0.));
return float3(0,0,100.*clamp(h,-limit,limit)*saturate(Motion.x));
"""
if not u.PluginBlueprintLibrary.get_plugin_base_dir("DreamHydroLab"):
    raise RuntimeError("Enable DreamHydroLab before generating the material")
existing = assets.does_asset_exist(path)
if existing:
    mat = assets.load_asset(path)
else:
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
if not mat or not isinstance(mat, u.Material):
    raise RuntimeError(path)
signature = "HydroLab mapped whitewater"
if existing:
    old = editor.get_material_property_input_node(mat, prop.MP_BASE_COLOR)
    if not isinstance(old, u.MaterialExpressionCustom) or old.get_editor_property("description") != signature:
        raise RuntimeError("Refusing to replace an unrelated asset at " + path)

mat.set_editor_properties(
    dict(
        blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
        translucency_lighting_mode=u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING,
        two_sided=True,
        tangent_space_normal=True,
    )
)


def node(cls, x, y, **props):
    if existing:
        return None
    part = editor.create_material_expression(mat, cls, x, y)
    if props:
        part.set_editor_properties(props)
    return part


def custom(title, text, channel, y, values, extra=()):
    if existing:
        part = editor.get_material_property_input_node(mat, channel)
        if not part or part.get_editor_property("description") != title:
            raise RuntimeError("Missing authored node " + title)
        part.set_editor_property("code", text)
        return
    inputs = []
    for key, _ in values:
        pin = u.CustomInput()
        pin.set_editor_property("input_name", key)
        inputs.append(pin)
    outputs = []
    for key, _, kind in extra:
        out = u.CustomOutput()
        out.set_editor_properties(dict(output_name=key, output_type=kind))
        outputs.append(out)
    part = node(
        u.MaterialExpressionCustom,
        -375,
        y,
        description=title,
        code=text,
        inputs=inputs,
        additional_outputs=outputs,
        output_type=ty.CMOT_FLOAT3,
    )
    for key, src in values:
        assert editor.connect_material_expressions(src, "", part, key), key
    assert editor.connect_material_property(part, "", channel)
    for key, target, _ in extra:
        assert editor.connect_material_property(part, key, target), key


def texture(key, y):
    return node(
        u.MaterialExpressionTextureObjectParameter,
        -1080,
        y,
        parameter_name=key,
        texture=u.load_asset("/Engine/EngineResources/Black"),
    )


inputs = [
    ("Chart", node(u.MaterialExpressionTextureCoordinate, -1080, -500, coordinate_index=0)),
    ("Motion", node(u.MaterialExpressionTextureCoordinate, -1080, -325, coordinate_index=2)),
    ("Section", node(u.MaterialExpressionTextureCoordinate, -1080, -150, coordinate_index=3)),
    ("Clock", node(u.MaterialExpressionTime, -1080, 15)),
    (
        "Grid",
        node(
            u.MaterialExpressionVectorParameter,
            -1080,
            160,
            parameter_name="HydroGrid",
            default_value=u.LinearColor(1.0, 1.0, 0.0, 0.0),
        ),
    ),
    ("HydroFlow", texture("HydroFlow", 385)),
]
custom("HydroLab mapped crests", wave, prop.MP_WORLD_POSITION_OFFSET, -550, inputs)
inputs.extend(
    [
        ("HydroFroth", texture("HydroFroth", 600)),
        ("Eye", node(u.MaterialExpressionCameraVectorWS, -1080, 825)),
    ]
)
custom(
    signature,
    optics,
    prop.MP_BASE_COLOR,
    30,
    inputs,
    [
        ("Coverage", prop.MP_OPACITY, ty.CMOT_FLOAT1),
        ("SurfaceRoughness", prop.MP_ROUGHNESS, ty.CMOT_FLOAT1),
        ("WaveNormal", prop.MP_NORMAL, ty.CMOT_FLOAT3),
        ("Glow", prop.MP_EMISSIVE_COLOR, ty.CMOT_FLOAT3),
    ],
)
if not existing:
    assert editor.connect_material_property(
        node(u.MaterialExpressionConstant, -245, 510, r=0.24), "", prop.MP_SPECULAR
    )
errors = editor.recompile_material(mat)
if errors:
    raise RuntimeError(str(list(errors)))
assert assets.save_loaded_asset(mat, False)
u.log("HYDRO_MAP_RIVER_MATERIAL_OK " + path)
