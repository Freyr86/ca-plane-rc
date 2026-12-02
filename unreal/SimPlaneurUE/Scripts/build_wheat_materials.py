"""Import the wheat cutout and build its near/distant, weather-driven materials.

Run using UnrealEditor-Cmd -run=pythonscript -script=<this file> -nullrhi.
The source PNG and its generation prompt remain in ArtSource/Wheat.
"""
from pathlib import Path
import unreal as u

assets = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
folder = "/Game/Meadow/Wheat"
assets.make_directory(folder)
source = Path(__file__).resolve().parents[1] / "ArtSource/Wheat/wheat-clump.png"
assert source.is_file(), source
texture_path = folder + "/T_WheatClump"
if not assets.does_asset_exist(texture_path):
    task = u.AssetImportTask()
    task.set_editor_property("filename", str(source))
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("destination_name", "T_WheatClump")
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture = assets.load_asset(texture_path)
assert isinstance(texture, u.Texture2D), texture_path
texture.set_editor_property("srgb", True)
texture.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_DEFAULT)
texture.set_editor_property("power_of_two_mode", u.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO)
texture.set_editor_property("max_texture_size", 2048)
texture.set_editor_property("do_scale_mips_for_alpha_coverage", True)
texture.set_editor_property("alpha_coverage_thresholds", u.Vector4(0, 0, 0, .4))
assets.save_loaded_asset(texture, False)


def make(name, foliage):
    path = folder + "/" + name
    mat = assets.load_asset(path) if assets.does_asset_exist(path) else (
        u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew()))
    mat.set_editor_property("blend_mode", u.BlendMode.BLEND_MASKED)
    mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE if foliage else u.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("opacity_mask_clip_value", .4)
    mat.set_editor_property("used_with_instanced_static_meshes", foliage)
    mat.set_editor_property("dithered_lod_transition", foliage)
    expressions = list(edit.get_material_expressions(mat))

    def node(cls, label):
        tag = "Wheat:" + label
        found = [e for e in expressions if isinstance(e, cls) and str(e.get_editor_property("desc")) == tag]
        assert len(found) <= 1, tag
        result = found[0] if found else edit.create_material_expression(mat, cls)
        if not found:
            expressions.append(result)
        result.set_editor_property("desc", tag)
        return result

    def param(name, value):
        vector = isinstance(value, tuple)
        result = node(u.MaterialExpressionVectorParameter if vector else u.MaterialExpressionScalarParameter, name)
        result.set_editor_property("parameter_name", name)
        result.set_editor_property("default_value", u.LinearColor(*value) if vector else value)
        return result

    def custom(label, code, inputs, scalar=False):
        result = node(u.MaterialExpressionCustom, label)
        result.set_editor_property("code", code)
        result.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT1 if scalar else u.CustomMaterialOutputType.CMOT_FLOAT3)
        entries = []
        for name in inputs:
            entry = u.CustomInput()
            entry.set_editor_property("input_name", name)
            entries.append(entry)
        result.set_editor_property("inputs", entries)
        for name, (origin, pin) in inputs.items():
            assert edit.connect_material_expressions(origin, pin, result, name), name
        return result

    def bind(origin, prop, pin=""):
        assert edit.connect_material_property(origin, pin, prop), prop

    pos = node(u.MaterialExpressionWorldPosition, "WorldPosition")
    eye = node(u.MaterialExpressionCameraPositionWS, "Eye")
    clock = param("WheatTime", 0.)
    wind = param("WindDirection", (-.98, -.2, 0., 1.))
    speed = param("WindStrength", 4.5)
    start = param("NearFadeStart", 14000.)
    end = param("NearFadeEnd", 20000.)
    transition = custom("DistanceTransition", "return smoothstep(Start,max(Start+1.,End),distance(P,Eye));",
                        {"P": (pos, ""), "Eye": (eye, ""), "Start": (start, ""), "End": (end, "")}, True)
    fade = custom("Visibility", "return 1.-F;" if foliage else "return F;", {"F": (transition, "")}, True)
    dither = node(u.MaterialExpressionMaterialFunctionCall, "DistanceDither")
    dither_function = u.load_object(None, "/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA.DitherTemporalAA")
    assert dither_function, "Engine DitherTemporalAA function"
    dither.set_editor_property("material_function", dither_function)
    pins = [str(pin) for pin in edit.get_material_expression_input_names(dither)]
    alpha_pin = next((pin for pin in pins if "Alpha" in pin), pins[0] if pins else None)
    assert alpha_pin, pins
    assert edit.connect_material_expressions(fade, "", dither, alpha_pin), pins
    if foliage:
        atlas = node(u.MaterialExpressionTextureSampleParameter2D, "WheatAtlas")
        atlas.set_editor_property("parameter_name", "WheatAtlas")
        atlas.set_editor_property("texture", texture)
        seed = node(u.MaterialExpressionPerInstanceRandom, "TuftVariation")
        weight = node(u.MaterialExpressionVertexColor, "HeightWeight")
        colour = custom("WheatColour", """
float broad=.5+.5*sin(P.x*.00063+sin(P.y*.00084)*1.7);
float variation=.84+.22*V+.07*broad;
// Keep the photographed grain detail while staying in a restrained straw palette.
return C*float3(.88,.86,.78)*variation;
""", {"P": (pos, ""), "C": (atlas, "RGB"), "V": (seed, "")})
        opacity = custom("WheatMask", "return A*F;", {"A": (atlas, "A"), "F": (dither, "")}, True)
        offset = custom("WheatWind", """
float h=saturate(H), s=clamp(S,0.,10.);
float2 dir=normalize(W.xy+float2(.0001,0));
float2 crosswind=float2(-dir.y,dir.x);
float wave=sin(dot(P.xy,float2(.0012,.0009))-T*(.7+s*.16));
float fine=sin(dot(P.xy,float2(.006,.004))+T*2.3+V*6.283);
float bend=s*(1.6+.65*wave+.16*fine);
return h*h*float3(dir*bend+crosswind*fine*s*.18,-abs(bend)*.055);
""", {"P": (pos, ""), "T": (clock, ""), "W": (wind, "RGB"), "S": (speed, ""),
       "H": (weight, "R"), "V": (seed, "")})
        subsurface = custom("TransmittedLight", "return C*.24;", {"C": (colour, "")})
        bind(subsurface, u.MaterialProperty.MP_SUBSURFACE_COLOR)
        bind(offset, u.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    else:
        # Keep the cheap remote representation, but vary it continuously across
        # patch boundaries. Its opacity is exactly zero beside the observer.
        colour = custom("DistantWheatColour", """
float broad=sin(P.x*.0011+sin(P.y*.0007)*1.4)*.5+.5;
float fleck=sin(P.x*.063+sin(P.y*.071)*2.)*sin(P.y*.057-P.x*.033);
float wave=sin(P.x*.0012+P.y*.0009-T*(.7+S*.16));
return lerp(float3(.28,.188,.061),float3(.47,.332,.128),broad)*(.92+.07*fleck+.025*wave);
""", {"P": (pos, ""), "T": (clock, ""), "S": (speed, "")})
        opacity = dither
    bind(colour, u.MaterialProperty.MP_BASE_COLOR)
    bind(opacity, u.MaterialProperty.MP_OPACITY_MASK)
    bind(param("Roughness", .88), u.MaterialProperty.MP_ROUGHNESS)
    bind(param("Specular", .15), u.MaterialProperty.MP_SPECULAR)
    edit.recompile_material(mat)
    assert assets.save_loaded_asset(mat, False), path
    u.log("WHEAT_MATERIAL_READY " + path)


make("M_WheatFoliage", True)
make("M_WheatDistant", False)
u.log("WHEAT_ASSETS_READY texture=" + texture_path + " near_distance_m=140 far_distance_m=200")
