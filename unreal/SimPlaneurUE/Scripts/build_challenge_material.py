"""Create the translucent, vertex-coloured surface used by challenge cylinders.

Run with UnrealEditor-Cmd -run=pythonscript -script=<this file> -nullrhi -unattended -nop4.
Tint defaults to white; opacity is vertex alpha multiplied by Opacity (0.14).
Open cylinders can fade their upper band by supplying zero vertex alpha there.
"""
import json
import unreal as u

assets = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
folder = "/Game/Materials"
name = "M_ChallengeCylinder"
path = folder + "/" + name
assets.make_directory(folder)
mat = assets.load_asset(path) if assets.does_asset_exist(path) else (
    u.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, u.Material, u.MaterialFactoryNew()))
assert isinstance(mat, u.Material), path

# Reuse tagged nodes when rerun: an existing material may already be referenced
# by a class default object, so deleting its expressions is unsafe in UE 5.8.
expressions = list(edit.get_material_expressions(mat))


def node(cls, x, y, label):
    tag = "ChallengeCylinder:" + label
    matches = [item for item in expressions
               if isinstance(item, cls) and str(item.get_editor_property("desc")) == tag]
    assert len(matches) <= 1, tag
    result = matches[0] if matches else edit.create_material_expression(mat, cls, x, y)
    if not matches:
        expressions.append(result)
    result.set_editor_property("desc", tag)
    return result


def connect(source, target, pin, output=""):
    assert edit.connect_material_expressions(source, output, target, pin), (source, target, pin)


settings = {
    "blend_mode": u.BlendMode.BLEND_TRANSLUCENT,
    "shading_model": u.MaterialShadingModel.MSM_UNLIT,
    "two_sided": True,
    "disable_depth_test": False,
    "cast_ray_traced_shadows": False,
    "use_translucency_vertex_fog": True,
    "apply_cloud_fogging": False,
}
for key, value in settings.items():
    mat.set_editor_property(key, value)

vertex = node(u.MaterialExpressionVertexColor, -900, 0, "VertexColor")
tint = node(u.MaterialExpressionVectorParameter, -900, 150, "Tint")
tint.set_editor_property("parameter_name", "Tint")
tint.set_editor_property("default_value", u.LinearColor(1., 1., 1., 1.))
colour = node(u.MaterialExpressionMultiply, -650, 0, "TintedColor")
connect(vertex, colour, "A")
connect(tint, colour, "B")

# The physical daylight camera uses exposure compensation -12.6. Cancel that
# exposure for this guidance surface instead of baking an arbitrary large glow.
# The resulting screen colour stays moderate, including at dawn or at night.
stable_colour = node(u.MaterialExpressionEyeAdaptationInverse, -300, 0, "StableColor")
inverse_weight = node(u.MaterialExpressionConstant, -650, 160, "ExposureWeight")
inverse_weight.set_editor_property("r", 1.)
inverse_pins = [str(pin) for pin in edit.get_material_expression_input_names(stable_colour)]
assert len(inverse_pins) == 2, inverse_pins
connect(colour, stable_colour, inverse_pins[0])
connect(inverse_weight, stable_colour, inverse_pins[1])
assert edit.connect_material_property(stable_colour, "", u.MaterialProperty.MP_EMISSIVE_COLOR)

opacity = node(u.MaterialExpressionScalarParameter, -900, 360, "Opacity")
opacity.set_editor_property("parameter_name", "Opacity")
opacity.set_editor_property("default_value", .14)
alpha = node(u.MaterialExpressionMultiply, -300, 350, "VertexOpacity")
connect(vertex, alpha, "A", "A")
connect(opacity, alpha, "B")
assert edit.connect_material_property(alpha, "", u.MaterialProperty.MP_OPACITY)

edit.recompile_material(mat)
assert assets.save_loaded_asset(mat, False), path
for key, value in settings.items():
    assert mat.get_editor_property(key) == value, (key, mat.get_editor_property(key))
assert str(tint.get_editor_property("parameter_name")) == "Tint"
assert str(opacity.get_editor_property("parameter_name")) == "Opacity"
assert abs(float(opacity.get_editor_property("default_value")) - .14) < 1.e-6
assert all(abs(getattr(tint.get_editor_property("default_value"), channel) - 1.) < 1.e-6
           for channel in ("r", "g", "b", "a"))
assert edit.get_num_material_expressions(mat) == 7
u.log("CHALLENGE_MATERIAL_READY " + json.dumps({
    "asset": path,
    "translucent": True,
    "unlit": True,
    "two_sided": True,
    "depth_test": True,
    "ray_traced_shadows": False,
    "tint": [1., 1., 1., 1.],
    "opacity": .14,
    "vertex_alpha": True,
    "inverse_exposure": True,
    "inverse_input_pins": inverse_pins,
}, sort_keys=True))
