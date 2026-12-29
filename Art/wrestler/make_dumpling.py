"""Exports the dumpling for Unreal.

  pip install -r Art/requirements.txt
  python3 Art/wrestler/make_dumpling.py Art/out/SK_Dumpling.fbx

The game needs more than a plain color for each point, so all of it travels in the texture
coordinates, which nothing on the way rounds or corrects:

  0: roughness, how much of the player's color
  1: red, green
  2: blue, whether it's dough
"""
import sys

import bpy
import numpy as np

import dumpling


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


def make_mesh(model):
    parts = model.parts
    starts = np.cumsum([0] + [len(part["points"]) for part in parts])
    points = np.concatenate([part["points"] for part in parts])
    faces = np.concatenate([part["faces"] + start for part, start in zip(parts, starts)])
    mesh = bpy.data.meshes.new("SK_Dumpling")
    mesh.from_pydata(points.tolist(), [], faces.tolist())
    mesh.polygons.foreach_set("use_smooth", [True] * len(faces))
    mesh.update()

    color = np.concatenate([part["color"] for part in parts])
    player = np.concatenate([part["player"] for part in parts])
    rough = np.concatenate([part["rough"] for part in parts])
    dough = np.concatenate([part["dough"] for part in parts])
    corners = np.array([loop.vertex_index for loop in mesh.loops])
    # Unreal counts the second number from the other end.
    pairs = {
        "Look": (rough, 1 - player),
        "RedGreen": (color[:, 0], 1 - color[:, 1]),
        "Blue": (color[:, 2], 1 - dough),
    }
    for name, (first, second) in pairs.items():
        layer = mesh.uv_layers.new(name=name, do_init=False)
        layer.data.foreach_set("uv", np.stack([first, second], -1)[corners].astype(np.float32).ravel())

    # Where a part knows its true roundness, use that instead of the triangles'.
    normals = np.array([vertex.normal[:] for vertex in mesh.vertices])
    for part, start in zip(parts, starts):
        if part["normals"] is not None:
            normals[start : start + len(part["points"])] = part["normals"]
    mesh.normals_split_custom_set_from_vertices(normals.tolist())
    return mesh, starts


def make_skeleton(model):
    armature = bpy.data.armatures.new("Armature")
    skeleton = link("Armature", armature)
    bpy.context.view_layer.objects.active = skeleton
    bpy.ops.object.mode_set(mode="EDIT")
    for name, (parent, head, tail) in model.bones.items():
        bone = armature.edit_bones.new(name)
        bone.head, bone.tail = head, tail
        if parent:
            bone.parent = armature.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    return skeleton


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    units = bpy.context.scene.unit_settings
    units.system, units.scale_length = "METRIC", 0.01

    model = dumpling.build(thin)
    mesh, starts = make_mesh(model)
    wrestler = link("SK_Dumpling", mesh)
    mesh.materials.append(bpy.data.materials.new("M_Wrestler"))
    skeleton = make_skeleton(model)

    for name in model.bones:
        group = wrestler.vertex_groups.new(name=name)
        for part, start in zip(model.parts, starts):
            for index, share in enumerate(part["weights"].get(name, [])):
                if share > 0.004:
                    group.add([int(start) + index], float(share), "REPLACE")
    wrestler.parent = skeleton
    wrestler.modifiers.new("Armature", "ARMATURE").object = skeleton

    rest = np.array([vertex.co[:] for vertex in mesh.vertices])
    wrestler.shape_key_add(name="Basis")
    for name in sorted({name for part in model.parts for name in part["shapes"]}):
        moved = rest.copy()
        for part, start in zip(model.parts, starts):
            if name in part["shapes"]:
                moved[start : start + len(part["points"])] += part["shapes"][name]
        key = wrestler.shape_key_add(name=name, from_mix=False)
        key.data.foreach_set("co", moved.astype(np.float32).ravel())

    bpy.ops.export_scene.fbx(
        filepath=sys.argv[-1],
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
    print(f"{len(rest)} points, {len(mesh.polygons)} triangles, {len(model.bones)} bones")


main()
