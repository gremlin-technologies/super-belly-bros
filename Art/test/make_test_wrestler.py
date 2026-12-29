"""Builds a plain wrestler out of balls, only to prove that Blender's bones, belly shapes and
colors arrive in the game. It is never shown to players, and goes away once a finished one is in.

  pip install bpy==5.3.1
  python3 Art/test/make_test_wrestler.py Art/out/SK_TestWrestler.fbx
"""
import sys

import bpy
from mathutils import Vector

# One Blender unit is one centimeter, as in Unreal, so nothing gets scaled on the way.
# The wrestler faces -Y with the feet at zero.
BONES = {
    # name: (parent, head, tail)
    "root": (None, (0, 0, 0), (0, 0, 15)),
    "pelvis": ("root", (0, 0, 50), (0, 0, 72)),
    "spine": ("pelvis", (0, 0, 72), (0, 0, 118)),
    "belly": ("spine", (0, -10, 82), (0, -60, 82)),
    "head": ("spine", (0, 0, 122), (0, 0, 180)),
}
for side, x in (("l", 1), ("r", -1)):
    BONES[f"upperarm_{side}"] = ("spine", (46 * x, 0, 108), (66 * x, -3, 94))
    BONES[f"lowerarm_{side}"] = (f"upperarm_{side}", (66 * x, -3, 94), (74 * x, -12, 76))
    BONES[f"thigh_{side}"] = ("pelvis", (27 * x, 0, 46), (29 * x, 0, 20))
    BONES[f"foot_{side}"] = (f"thigh_{side}", (29 * x, 0, 20), (29 * x, -20, 8))

SKIN = (0.95, 0.80, 0.55, 1.0)
BELT = (0.80, 0.10, 0.06, 1.0)
WHITE = (0.95, 0.95, 0.95, 1.0)
BLACK = (0.02, 0.02, 0.02, 1.0)
# bone, middle, radii, color
BALLS = [
    ("spine", (0, 2, 82), (58, 52, 50), SKIN),
    ("belly", (0, -22, 82), (55, 53, 48), SKIN),
    ("pelvis", (0, -4, 54), (57, 54, 12), BELT),
    ("head", (0, 0, 150), (42, 38, 50), SKIN),
    ("head", (16, -32, 158), (12, 12, 12), WHITE),
    ("head", (-16, -32, 158), (12, 12, 12), WHITE),
    ("head", (16, -42, 158), (6, 5, 6), BLACK),
    ("head", (-16, -42, 158), (6, 5, 6), BLACK),
]
for side, x in (("l", 1), ("r", -1)):
    BALLS += [
        (f"upperarm_{side}", (56 * x, -1, 101), (17, 15, 17), SKIN),
        (f"lowerarm_{side}", (72 * x, -9, 80), (14, 14, 16), SKIN),
        (f"thigh_{side}", (28 * x, 0, 32), (19, 19, 22), SKIN),
        (f"foot_{side}", (29 * x, -8, 9), (17, 25, 9), SKIN),
    ]


def make_mesh():
    vertices, faces, colors, bones = [], [], [], []
    around, down = 32, 16
    ball = bpy.data.meshes.new("ball")
    import bmesh

    shape = bmesh.new()
    bmesh.ops.create_uvsphere(shape, u_segments=around, v_segments=down, radius=1.0)
    shape.to_mesh(ball)
    shape.free()
    for bone, middle, radii, color in BALLS:
        first = len(vertices)
        for vertex in ball.vertices:
            vertices.append(tuple(m + r * c for m, r, c in zip(middle, radii, vertex.co)))
            colors.append(color)
            bones.append(bone)
        faces += [tuple(first + index for index in face.vertices) for face in ball.polygons]
    mesh = bpy.data.meshes.new("SK_TestWrestler")
    mesh.from_pydata(vertices, [], faces)
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    layer = mesh.color_attributes.new("Color", "BYTE_COLOR", "CORNER")
    for loop in mesh.loops:
        layer.data[loop.index].color = colors[loop.vertex_index]
    mesh.uv_layers.new(name="UVMap")
    return mesh, bones


def make_skeleton():
    armature = bpy.data.armatures.new("Armature")
    skeleton = bpy.data.objects.new("Armature", armature)
    bpy.context.scene.collection.objects.link(skeleton)
    bpy.context.view_layer.objects.active = skeleton
    bpy.ops.object.mode_set(mode="EDIT")
    for name, (parent, head, tail) in BONES.items():
        bone = armature.edit_bones.new(name)
        bone.head, bone.tail = head, tail
        if parent:
            bone.parent = armature.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    return skeleton


def add_belly_shapes(wrestler):
    middle = Vector((0, -30, 82))
    wrestler.shape_key_add(name="Basis")
    for name, back, wide in (("belly_squash", 34, 1.25), ("belly_bulge", -22, 1.12)):
        key = wrestler.shape_key_add(name=name, from_mix=False)
        for vertex in wrestler.data.vertices:
            weight = max(0.0, 1.0 - (vertex.co - middle).length / 75.0)
            if weight > 0.0:
                spread = 1.0 + (wide - 1.0) * weight
                key.data[vertex.index].co = (
                    vertex.co.x * spread,
                    vertex.co.y + back * weight,
                    middle.z + (vertex.co.z - middle.z) * spread,
                )


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    units = bpy.context.scene.unit_settings
    units.system, units.scale_length = "METRIC", 0.01

    mesh, bones = make_mesh()
    wrestler = bpy.data.objects.new("SK_TestWrestler", mesh)
    bpy.context.scene.collection.objects.link(wrestler)
    mesh.materials.append(bpy.data.materials.new("M_Wrestler"))
    skeleton = make_skeleton()
    for name in BONES:
        group = wrestler.vertex_groups.new(name=name)
        group.add([index for index, bone in enumerate(bones) if bone == name], 1.0, "REPLACE")
    wrestler.parent = skeleton
    wrestler.modifiers.new("Armature", "ARMATURE").object = skeleton
    add_belly_shapes(wrestler)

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
        colors_type="LINEAR",
        bake_anim=False,
    )
    print(f"{len(mesh.vertices)} vertices, {len(BONES)} bones, 2 belly shapes")


main()
