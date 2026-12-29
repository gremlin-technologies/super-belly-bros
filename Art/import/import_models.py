"""Turns the models in Art/ into Unreal's own files, inside the Unreal editor.

tools/ci/unreal.sh runs it before the tests and the packaging:
  UnrealEditor-Cmd Game/Sumo.uproject -EnablePlugins=PythonScriptPlugin -run=pythonscript \
    -script=Art/import/import_models.py

It reads the exports in Art/out, which tools/ci/build_models.sh makes with Blender. What it
makes goes to Game/Content/Art. Neither is committed: the Blender scripts are the source.
"""
import pathlib

import unreal

ART = pathlib.Path(__file__).resolve().parents[1]
FOLDER = "/Game/Art"
MODELS = sorted((ART / "out").glob("SK_*.fbx"))

assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
nodes = unreal.MaterialEditingLibrary


def make_material():
    """The model's own colors, times Tint, and toward Glow by GlowAmount for flashes."""
    path = f"{FOLDER}/M_Wrestler"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = tools.create_asset("M_Wrestler", FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    def add(kind, x, y, **properties):
        node = nodes.create_material_expression(material, kind, x, y)
        for name, value in properties.items():
            node.set_editor_property(name, value)
        return node

    paint = add(unreal.MaterialExpressionVertexColor, -900, 0)
    tint = add(
        unreal.MaterialExpressionVectorParameter, -900, 200,
        parameter_name="Tint", default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0),
    )
    glow = add(
        unreal.MaterialExpressionVectorParameter, -900, 400,
        parameter_name="Glow", default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0),
    )
    amount = add(unreal.MaterialExpressionScalarParameter, -900, 600, parameter_name="GlowAmount", default_value=0.0)
    shine = add(unreal.MaterialExpressionScalarParameter, -900, 700, parameter_name="Roughness", default_value=0.45)
    painted = add(unreal.MaterialExpressionMultiply, -600, 100)
    mixed = add(unreal.MaterialExpressionLinearInterpolate, -300, 200)
    links = [
        (paint, "", painted, "A"),
        (tint, "", painted, "B"),
        (painted, "", mixed, "A"),
        (glow, "", mixed, "B"),
        (amount, "", mixed, "Alpha"),
    ]
    for source, output, target, slot in links:
        if not nodes.connect_material_expressions(source, output, target, slot):
            raise RuntimeError(f"Couldn't connect {source.get_name()} to {slot} of {target.get_name()}")
    nodes.connect_material_property(mixed, "", unreal.MaterialProperty.MP_BASE_COLOR)
    nodes.connect_material_property(shine, "", unreal.MaterialProperty.MP_ROUGHNESS)
    # The packaged game can't add these later. Without them the wrestler would turn gray. They
    # come last, because a changed value also makes Unreal look at the new nodes. It can't
    # compile the material here, without a screen. Packaging does that.
    material.set_editor_property("used_with_skeletal_mesh", True)
    material.set_editor_property("used_with_morph_targets", True)
    assets.save_loaded_asset(material)
    return material


def import_model(file, material):
    if file.read_bytes()[:18] != b"Kaydara FBX Binary":
        raise RuntimeError(f"{file} isn't an FBX file.")

    options = unreal.FbxImportUI()
    for name, value in {
        "import_mesh": True,
        "import_as_skeletal": True,
        "mesh_type_to_import": unreal.FBXImportType.FBXIT_SKELETAL_MESH,
        "import_animations": False,
        "import_materials": False,
        "import_textures": False,
        "create_physics_asset": False,
    }.items():
        options.set_editor_property(name, value)
    for name, value in {
        "import_morph_targets": True,
        "vertex_color_import_option": unreal.VertexColorImportOption.REPLACE,
        "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
    }.items():
        options.skeletal_mesh_import_data.set_editor_property(name, value)

    task = unreal.AssetImportTask()
    for name, value in {
        "filename": str(file),
        "destination_path": FOLDER,
        "destination_name": file.stem,
        "replace_existing": True,
        "automated": True,
        "save": True,
        "options": options,
        "factory": unreal.FbxFactory(),
    }.items():
        task.set_editor_property(name, value)
    tools.import_asset_tasks([task])

    model = unreal.load_asset(f"{FOLDER}/{file.stem}")
    if not isinstance(model, unreal.SkeletalMesh):
        raise RuntimeError(f"{file.name} didn't become a wrestler. Unreal made {model}.")
    slots = list(model.materials)
    for slot in slots:
        slot.set_editor_property("material_interface", material)
    model.set_editor_property("materials", slots)
    # The skeleton is a file of its own, and nothing else saves it.
    for asset in (model, model.skeleton):
        if not assets.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError(f"Couldn't save {asset.get_name()}")
    unreal.log(f"Imported {file.name}: shapes {list(model.get_all_morph_target_names())}, {len(slots)} material")


if not MODELS:
    raise RuntimeError("Art/out has no models. Run tools/ci/build_models.sh first.")
paint = make_material()
for model_file in MODELS:
    import_model(model_file, paint)
unreal.log("All models are in.")
