# Art

Blender scripts. They are the source: change a number, and the next build has the new model.
The exports go to `Art/out` and are never committed.

| Folder | What's in it |
| --- | --- |
| `import/` | Runs inside Unreal in every build and turns the exports into the game's own files |
| `test/` | A plain wrestler made of balls that proves bones, belly shapes and colors arrive |

To build the models yourself, with Python 3.13:

```sh
pip install bpy==5.3.1
tools/ci/build_models.sh
```

## Rules for a wrestler

- One Blender unit is one centimeter. About 200 tall, feet at zero, facing -Y.
- The same bone names for every wrestler, and the shapes `belly_squash` and `belly_bulge`.
- Colors are painted on the points of the model. There are no textures.
- `import_models.py` gives every model the material `M_Wrestler`. Its values `Tint`, `Glow`,
  `GlowAmount` and `Roughness` can change while the game runs.
