"""Builds every model from its script and exports it for Unreal.

  pip install -r Art/requirements.txt
  python3 Art/make_models.py            all of them, into Art/out
  python3 Art/make_models.py Word_Bam   only this one

A color belongs to a point of the model, there are no textures. It travels in the texture
coordinates, which nothing on the way rounds or corrects:

  0: red, green
  1: blue, how much of the player's color
  2: how much of the skin, how much of the hair
  3: roughness, blush
"""
import concurrent.futures
import pathlib
import subprocess
import sys

import bpy
import numpy as np

from arena import hall, milk
from words import words
from wrestler import bodies, heads, mark, shoes

OUT = pathlib.Path(__file__).resolve().parent / "out"
# Every model by name, with what builds it.
MODELS = {
    **{f"Word_{name}": lambda name=name: words.build(name) for name in words.WORDS},
    **{f"Head_{name}": lambda name=name: heads.build(name, thin) for name in heads.HEADS},
    **{f"Body_{name}": lambda name=name: bodies.build(name, thin) for name in bodies.BODIES},
    "Mark": mark.build,
    **{f"Shoes_{name}": lambda name=name: shoes.build(name, thin) for name in shoes.SHOES},
    # Each arena has a floor with its edge, what's around it and a bench.
    "Cookie_Floor": milk.cookie,
    "Cookie_Edge": milk.cookie_edge,
    "Cookie_Place": lambda: milk.place(thin),
    "Cookie_Bench": milk.wafer,
    "Cookie_Splash": milk.splash,
    "Cookie_Glass": milk.glass,
    "Hall_Floor": hall.ring,
    "Hall_Edge": hall.ring_edge,
    "Hall_Place": lambda: hall.place(thin),
    "Hall_Bench": hall.bench,
}


def link(name, data):
    thing = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(thing)
    return thing


def thin(points, faces, count):
    """The same surface with about `count` triangles."""
    mesh = bpy.data.meshes.new("thin")
    mesh.from_pydata(points.tolist(), [], faces.tolist())
    thing = link("thin", mesh)
    modifier = thing.modifiers.new("Thin", "DECIMATE")
    modifier.ratio = min(1.0, count / len(faces))
    result = thing.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    result.calc_loop_triangles()
    points = np.array([vertex.co[:] for vertex in result.vertices], float)
    faces = np.array([triangle.vertices[:] for triangle in result.loop_triangles])
    bpy.data.objects.remove(thing)
    return points, faces


def check_outward(parts):
    """Stops when any part is inside out.

    Unreal only draws the front of a triangle, so an inside-out part is a hole you can look into.
    Blender draws both sides, and hides it.
    """
    middle = np.concatenate([part["points"] for part in parts]).mean(0)
    for index, part in enumerate(parts):
        a, b, c = (part["points"][part["faces"][:, corner]] for corner in range(3))
        ways = np.cross(b - a, c - a)
        if part["normals"] is not None:
            # It knows where its front is.
            right = np.mean(np.einsum("ij,ij->i", ways, part["normals"][part["faces"][:, 0]]) > 0) > 0.75
        else:
            # A round part holds some room, seen from its own middle. A flat one holds none, and has
            # to face away from the rest.
            room = np.einsum("ij,ij->", a - part["points"].mean(0), ways)
            if abs(room) < 0.02 * np.linalg.norm(ways, axis=1).sum() * np.ptp(part["points"], axis=0).max():
                room = np.einsum("ij,ij->", a - middle, ways)
            right = room > 0
        if not right:
            raise RuntimeError(f"Part {index}, on {next(iter(part['weights']))}, is inside out.")


def make_mesh(name, parts, starts):
    points = np.concatenate([part["points"] for part in parts])
    faces = np.concatenate([part["faces"] + start for part, start in zip(parts, starts)])
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points.tolist(), [], faces.tolist())
    mesh.polygons.foreach_set("use_smooth", [True] * len(faces))
    mesh.update()

    color, *more = (
        np.concatenate([part[what] for part in parts]) for what in ("color", "player", "skin", "hair", "rough", "blush")
    )
    player, skin, hair, rough, blush = more
    corners = np.array([loop.vertex_index for loop in mesh.loops])
    # Unreal counts the second number from the other end.
    pairs = {
        "RedGreen": (color[:, 0], 1 - color[:, 1]),
        "BluePlayer": (color[:, 2], 1 - player),
        "SkinHair": (skin, 1 - hair),
        "RoughBlush": (rough, 1 - blush),
    }
    for pair, (first, second) in pairs.items():
        layer = mesh.uv_layers.new(name=pair, do_init=False)
        layer.data.foreach_set("uv", np.stack([first, second], -1)[corners].astype(np.float32).ravel())

    # Where a part knows its true roundness, use that instead of the triangles'.
    normals = np.array([vertex.normal[:] for vertex in mesh.vertices])
    for part, start in zip(parts, starts):
        if part["normals"] is not None:
            normals[start : start + len(part["points"])] = part["normals"]
    mesh.normals_split_custom_set_from_vertices(normals.tolist())
    return mesh


def make_skeleton(parts):
    armature = bpy.data.armatures.new("Armature")
    skeleton = link("Armature", armature)
    bpy.context.view_layer.objects.active = skeleton
    bpy.ops.object.mode_set(mode="EDIT")
    for name, (parent, head, tail) in parts.bones.items():
        bone = armature.edit_bones.new(name)
        bone.head, bone.tail = head, tail
        if parent:
            bone.parent = armature.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    return skeleton


def make_model(name):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    units = bpy.context.scene.unit_settings
    units.system, units.scale_length = "METRIC", 0.01

    parts = MODELS[name]()
    check_outward(parts)
    starts = np.cumsum([0] + [len(part["points"]) for part in parts])
    mesh = make_mesh(f"SK_{name}", parts, starts)
    model = link(f"SK_{name}", mesh)
    mesh.materials.append(bpy.data.materials.new("M_Model"))
    skeleton = make_skeleton(parts)

    for bone in parts.bones:
        group = model.vertex_groups.new(name=bone)
        for part, start in zip(parts, starts):
            for index, share in enumerate(part["weights"].get(bone, [])):
                if share > 0.004:
                    group.add([int(start) + index], float(share), "REPLACE")
    model.parent = skeleton
    model.modifiers.new("Armature", "ARMATURE").object = skeleton

    shapes = sorted({shape for part in parts for shape in part["shapes"]})
    if shapes:
        model.shape_key_add(name="Basis")
    rest = np.concatenate([part["points"] for part in parts])
    for shape in shapes:
        moved = rest.copy()
        for part, start in zip(parts, starts):
            if shape in part["shapes"]:
                moved[start : start + len(part["points"])] += part["shapes"][shape]
        key = model.shape_key_add(name=shape, from_mix=False)
        key.data.foreach_set("co", moved.astype(np.float32).ravel())

    bpy.ops.export_scene.fbx(
        filepath=str(OUT / f"SK_{name}.fbx"),
        object_types={"ARMATURE", "MESH"},
        axis_forward="-Y",
        axis_up="Z",
        global_scale=1.0,
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_NONE",
        add_leaf_bones=False,
        use_armature_deform_only=False,
        mesh_smooth_type="FACE",
        bake_anim=False,
    )
    return f"{name}: {len(rest)} points, {len(mesh.polygons)} triangles, {len(parts.bones)} bones, {len(shapes)} shapes"


def main():
    OUT.mkdir(exist_ok=True)
    if sys.argv[1:]:
        for name in sys.argv[1:]:
            print(make_model(name))
        return
    # Each in a process of its own: several at a time, and nothing of one is left in the next.
    run = lambda name: subprocess.run([sys.executable, __file__, name], capture_output=True, text=True)
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        results = list(pool.map(run, MODELS))
    for name, result in zip(MODELS, results):
        if result.returncode:
            raise SystemExit(f"{name} failed.\n{result.stdout}{result.stderr}")
        print(result.stdout.strip().splitlines()[-1])


if __name__ == "__main__":
    main()
