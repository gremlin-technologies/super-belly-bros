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
    """The model's own colors plus the player's. make_dumpling.py says where they travel.

    The game can change these while it runs: Player, Dough and DoughAmount for ridiculous mode,
    and Glow and GlowAmount for a flash.
    """
    path = f"{FOLDER}/M_Wrestler"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = tools.create_asset("M_Wrestler", FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    spot = [0]

    def add(kind, inputs=(), **properties):
        spot[0] += 1
        node = nodes.create_material_expression(material, kind, -2400 + 150 * spot[0], 120 * (spot[0] % 5))
        for name, value in properties.items():
            node.set_editor_property(name, value)
        for slot, source in inputs:
            if not nodes.connect_material_expressions(source, "", node, slot):
                raise RuntimeError(f"Couldn't connect {source.get_name()} to {slot} of {node.get_name()}")
        return node

    def number(name, value):
        return add(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def color(name, red, green, blue):
        value = unreal.LinearColor(red, green, blue, 1.0)
        return add(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=value)

    def one_of(pair, second):
        return add(unreal.MaterialExpressionComponentMask, [("", pair)], r=not second, g=second, b=False, a=False)

    def multiply(a, b):
        return add(unreal.MaterialExpressionMultiply, [("A", a), ("B", b)])

    def mix(a, b, share):
        return add(unreal.MaterialExpressionLinearInterpolate, [("A", a), ("B", b), ("Alpha", share)])

    look, red_green, blue = (
        add(unreal.MaterialExpressionTextureCoordinate, coordinate_index=index) for index in range(3)
    )
    base = add(unreal.MaterialExpressionAppendVector, [("A", red_green), ("B", one_of(blue, False))])
    players = multiply(color("Player", 0.8, 0.12, 0.08), one_of(look, True))
    painted = add(unreal.MaterialExpressionAdd, [("A", base), ("B", players)])
    dyed = mix(painted, color("Dough", 1.0, 0.5, 0.5), multiply(one_of(blue, True), number("DoughAmount", 0.0)))
    final = mix(dyed, color("Glow", 1.0, 1.0, 1.0), number("GlowAmount", 0.0))
    # A little light of its own, as if it came from all around. The game has no such light, and
    # soft dough with black shadows looks like plaster.
    around = multiply(final, number("Around", 0.16))
    for node, kind in (
        (final, unreal.MaterialProperty.MP_BASE_COLOR),
        (one_of(look, False), unreal.MaterialProperty.MP_ROUGHNESS),
        (around, unreal.MaterialProperty.MP_EMISSIVE_COLOR),
    ):
        if not nodes.connect_material_property(node, "", kind):
            raise RuntimeError(f"Couldn't use {node.get_name()} for {kind}")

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
