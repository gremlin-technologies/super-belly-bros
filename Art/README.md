# Art

Blender scripts. They are the source: change a number, and the next build has the new model.
The exports go to `Art/out` and are never committed.

| Folder | What's in it |
| --- | --- |
| `import/` | Runs inside Unreal in every build and turns the exports into the game's own files |
| `wrestler/` | The dumpling: `dumpling.py` is the design, `shapes.py` the geometry and `make_dumpling.py` the export |

To build the models yourself, with Python 3.13:

```sh
pip install -r Art/requirements.txt
tools/ci/build_models.sh
```

## Rules for a wrestler

- One Blender unit is one centimeter. About 200 tall, feet at zero, facing -Y.
- The game moves the bones in `SumoActing.cpp`. Its start positions have to match the model's,
  and the test `Sumo.Model` compares them.
- Every face is a mouth on a bone of its own, and the game shows one at a time. A new face needs a
  mouth in `dumpling.py` and a name in `FSumoActing::MouthBone`.
- Colors belong to the points of the model. There are no textures. They travel to Unreal as
  texture coordinates, and `make_dumpling.py` says which number is which.
- `import_models.py` gives every model the material `M_Wrestler`. Its values `Player`, `Dough`,
  `DoughAmount`, `Glow`, `GlowAmount` and `Around` can change while the game runs.
