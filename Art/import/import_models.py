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


class Graph:
    """A new material, and the nodes in it."""

    def __init__(self, name):
        path = f"{FOLDER}/{name}"
        if assets.does_asset_exist(path):
            assets.delete_asset(path)
        self.material = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
        self.count = 0

    def add(self, kind, inputs=(), **properties):
        self.count += 1
        spot = (-2400 + 150 * self.count, 120 * (self.count % 5))
        node = nodes.create_material_expression(self.material, kind, *spot)
        for name, value in properties.items():
            node.set_editor_property(name, value)
        for slot, source in inputs:
            if not nodes.connect_material_expressions(source, "", node, slot):
                raise RuntimeError(f"Couldn't connect {source.get_name()} to {slot} of {node.get_name()}")
        return node

    def numbers(self, *names):
        """What a point brings along, two numbers for each pair. make_models.py says which is which."""
        result = []
        for index in range(len(names) // 2):
            pair = self.add(unreal.MaterialExpressionTextureCoordinate, coordinate_index=index)
            for second in (False, True):
                mask = dict(r=not second, g=second, b=False, a=False)
                result.append(self.add(unreal.MaterialExpressionComponentMask, [("", pair)], **mask))
        return dict(zip(names, result))

    def color(self, red, green, blue):
        both = self.add(unreal.MaterialExpressionAppendVector, [("A", red), ("B", green)])
        return self.add(unreal.MaterialExpressionAppendVector, [("A", both), ("B", blue)])

    def value(self, name, value):
        """One that the game can change while it runs: a number, or a color of three."""
        if isinstance(value, tuple):
            value = unreal.LinearColor(*value, 1.0)
            return self.add(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=value)
        return self.add(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def multiply(self, a, b):
        return self.add(unreal.MaterialExpressionMultiply, [("A", a), ("B", b)])

    def sum(self, a, b):
        return self.add(unreal.MaterialExpressionAdd, [("A", a), ("B", b)])

    def minus(self, a, b):
        return self.add(unreal.MaterialExpressionSubtract, [("A", a), ("B", b)])

    def mix(self, a, b, share):
        return self.add(unreal.MaterialExpressionLinearInterpolate, [("A", a), ("B", b), ("Alpha", share)])

    def finish(self, outputs, shapes):
        for kind, node in outputs.items():
            if not nodes.connect_material_property(node, "", kind):
                raise RuntimeError(f"Couldn't use {node.get_name()} for {kind}")
        # The packaged game can't add these later. Without them the model would turn gray. They
        # come last, because a changed value also makes Unreal look at the new nodes. It can't
        # compile the material here, without a screen. Packaging does that.
        self.material.set_editor_property("used_with_skeletal_mesh", True)
        self.material.set_editor_property("used_with_morph_targets", shapes)
        assets.save_loaded_asset(self.material)
        return self.material


def make_word_material():
    """Paper and ink: the model's own colors, whatever the light does."""
    graph = Graph("M_Word")
    graph.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    point = graph.numbers("red", "green", "blue", "player")
    color = graph.color(point["red"], point["green"], point["blue"])
    return graph.finish({unreal.MaterialProperty.MP_EMISSIVE_COLOR: color}, shapes=False)


def make_wrestler_material():
    """The model's own colors, plus what the player picked: Player, Skin and Hair.

    Rainbow and RainbowAmount dye the skin with a mega belly, and Glow and GlowAmount are for a
    flash.
    """
    graph = Graph("M_Wrestler")
    point = graph.numbers("red", "green", "blue", "player", "skin", "hair", "rough", "blush")
    color = graph.color(point["red"], point["green"], point["blue"])
    color = graph.sum(color, graph.multiply(graph.value("Player", (0.8, 0.12, 0.08)), point["player"]))
    color = graph.sum(color, graph.multiply(graph.value("Hair", (0.07, 0.02, 0.01)), point["hair"]))
    skin = graph.mix(
        graph.value("Skin", (0.92, 0.51, 0.31)), graph.value("Rainbow", (1.0, 0.5, 0.5)), graph.value("RainbowAmount", 0.0)
    )
    # A blush is the skin itself, a little redder, so it suits every skin.
    white = graph.add(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    redder = graph.add(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(1.1, 0.66, 0.6, 1.0))
    skin = graph.multiply(skin, graph.mix(white, redder, point["blush"]))
    color = graph.sum(color, graph.multiply(skin, point["skin"]))
    final = graph.mix(color, graph.value("Glow", (1.0, 1.0, 1.0)), graph.value("GlowAmount", 0.0))
    # A little light of its own, as if it came from all around. The game has no such light, and
    # black shadows make a face hard to read.
    around = graph.multiply(final, graph.value("Around", 0.16))
    outputs = {
        unreal.MaterialProperty.MP_BASE_COLOR: final,
        unreal.MaterialProperty.MP_ROUGHNESS: point["rough"],
        unreal.MaterialProperty.MP_EMISSIVE_COLOR: around,
    }
    return graph.finish(outputs, shapes=True)


def make_floor_material(edge):
    """The model's own colors, seen from both sides. Glow and GlowAmount are for the warning.

    The top of a floor only shows between Inner and Outer. A point has how far out it is in `skin`,
    where 1 is ten meters. An edge shows the points with Broken in `player`, and goes straight out
    from the middle by Wide centimeters. A shape could do that too, but the engine can crash when a
    model gets its first one.
    """
    graph = Graph("M_Edge" if edge else "M_Floor")
    graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    graph.material.set_editor_property("two_sided", True)
    point = graph.numbers("red", "green", "blue", "player", "far", "hair", "rough", "blush")
    color = graph.color(point["red"], point["green"], point["blue"])
    final = graph.mix(color, graph.value("Glow", (1.0, 1.0, 1.0)), graph.value("GlowAmount", 0.0))
    half = graph.add(unreal.MaterialExpressionConstant, r=0.5)

    def past(a, b):
        """1 where a is more than b, 0 where it's less, and sharp in between."""
        more = graph.multiply(graph.minus(a, b), graph.add(unreal.MaterialExpressionConstant, r=1000.0))
        return graph.add(unreal.MaterialExpressionSaturate, [("", graph.sum(more, half))])

    outputs = {
        unreal.MaterialProperty.MP_BASE_COLOR: final,
        unreal.MaterialProperty.MP_ROUGHNESS: point["rough"],
        unreal.MaterialProperty.MP_EMISSIVE_COLOR: graph.multiply(final, graph.value("Around", 0.2)),
    }
    if edge:
        other = graph.minus(point["player"], graph.value("Broken", 0.0))
        outputs[unreal.MaterialProperty.MP_OPACITY_MASK] = past(half, graph.multiply(other, other))
        # Where the point was built, without its height, and how far that is from the middle.
        flat = graph.add(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(1.0, 1.0, 0.0, 0.0))
        way = graph.multiply(graph.add(unreal.MaterialExpressionPreSkinnedPosition), flat)
        square = graph.add(unreal.MaterialExpressionDotProduct, [("A", way), ("B", way)])
        far = graph.add(unreal.MaterialExpressionSquareRoot, [("", square)])
        way = graph.add(unreal.MaterialExpressionDivide, [("A", way), ("B", far)])
        outputs[unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET] = graph.add(
            unreal.MaterialExpressionTransform,
            [("", graph.multiply(way, graph.value("Wide", 0.0)))],
            transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
            transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD,
        )
    else:
        outputs[unreal.MaterialProperty.MP_OPACITY_MASK] = graph.multiply(
            past(graph.value("Outer", 100.0), point["far"]), past(point["far"], graph.value("Inner", -100.0))
        )
    return graph.finish(outputs, shapes=False)


def make_glass_material():
    """Clear, with the model's own colors, whatever the light does. `player` is how much less
    see-through a point is than the rest."""
    graph = Graph("M_Glass")
    graph.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    point = graph.numbers("red", "green", "blue", "player")
    clear = graph.add(unreal.MaterialExpressionConstant, r=0.2)
    outputs = {
        unreal.MaterialProperty.MP_EMISSIVE_COLOR: graph.color(point["red"], point["green"], point["blue"]),
        unreal.MaterialProperty.MP_OPACITY: graph.sum(clear, point["player"]),
    }
    return graph.finish(outputs, shapes=False)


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
WRESTLER = make_wrestler_material()
FLOOR, EDGE = make_floor_material(edge=False), make_floor_material(edge=True)
MATERIALS = {
    "SK_Word_": make_word_material(),
    "SK_Head_": WRESTLER,
    "SK_Body_": WRESTLER,
    "SK_Shoes_": WRESTLER,
    "SK_Mark": WRESTLER,
    # These are among an arena's models too, so they go first.
    "SK_Cookie_Glass": make_glass_material(),
    "SK_Cookie_Floor": FLOOR,
    "SK_Cookie_Edge": EDGE,
    "SK_Hall_Floor": FLOOR,
    "SK_Hall_Edge": EDGE,
    "SK_Cookie_": WRESTLER,
    "SK_Hall_": WRESTLER,
}
for model_file in MODELS:
    paint = next((paint for start, paint in MATERIALS.items() if model_file.name.startswith(start)), None)
    if not paint:
        raise RuntimeError(f"There's no material for {model_file.name}.")
    import_model(model_file, paint)
unreal.log("All models are in.")
