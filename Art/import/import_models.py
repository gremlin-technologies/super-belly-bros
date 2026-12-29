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


def make_word_material():
    """Paper and ink: the model's own colors, whatever the light does. make_models.py says where
    they travel."""
    path = f"{FOLDER}/M_Word"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = tools.create_asset("M_Word", FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)

    def add(kind, inputs=(), **properties):
        node = nodes.create_material_expression(material, kind)
        for name, value in properties.items():
            node.set_editor_property(name, value)
        for slot, source in inputs:
            if not nodes.connect_material_expressions(source, "", node, slot):
                raise RuntimeError(f"Couldn't connect {source.get_name()} to {slot} of {node.get_name()}")
        return node

    red_green, last = (add(unreal.MaterialExpressionTextureCoordinate, coordinate_index=index) for index in range(2))
    blue = add(unreal.MaterialExpressionComponentMask, [("", last)], r=True, g=False, b=False, a=False)
    color = add(unreal.MaterialExpressionAppendVector, [("A", red_green), ("B", blue)])
    if not nodes.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Couldn't use the color")

    # The packaged game can't add this later. Without it the word would turn gray. It comes last,
    # because a changed value also makes Unreal look at the new nodes. It can't compile the
    # material here, without a screen. Packaging does that.
    material.set_editor_property("used_with_skeletal_mesh", True)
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
        raise RuntimeError(f"{file.name} didn't become a model. Unreal made {model}.")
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
# Which material goes on which models, by the start of their names.
MATERIALS = {"SK_Word_": make_word_material()}
for model_file in MODELS:
    paint = next((paint for start, paint in MATERIALS.items() if model_file.name.startswith(start)), None)
    if not paint:
        raise RuntimeError(f"There's no material for {model_file.name}.")
    import_model(model_file, paint)
unreal.log("All models are in.")
