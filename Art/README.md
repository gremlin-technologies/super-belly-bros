# Art

Blender scripts. They are the source: change a number, and the next build has the new model.
The exports go to `Art/out` and are never committed.

| Where | What's in it |
| --- | --- |
| `make_models.py` | Builds and exports every model, and stops when one is inside out |
| `wrestler/` | Heads, bodies and shoes. `model.py` has what they share: the joints and the belly |
| `words/` | The words that pop up on a hit |
| `shared/` | What the model scripts have in common |
| `import/` | Runs inside Unreal in every build and turns the exports into the game's own files |

To build the models yourself, with Python 3.13:

```sh
pip install -r Art/requirements.txt
python3 Art/make_models.py
```

## Rules for a model

- One Blender unit is one centimeter. Feet at zero, facing -Y.
- Colors belong to the points of the model. There are no textures. They travel to Unreal as
  texture coordinates, and `make_models.py` says which number is which.
- A new model needs a line in `MODELS` in `make_models.py`, and its name decides which material it
  gets in `import/import_models.py`.
- A new word needs a line in `WORDS` in `words/words.py`, and one in `SumoWords`. A new letter goes in
  `LETTERS`.

## Rules for a wrestler

- Any head has to go with any body and any shoes. They only meet at the joints in `wrestler/model.py`,
  which `SumoActing.cpp` has too. The test `Sumo.Wrestler` compares them.
- No part knows what a player picked. A point has a color of its own, plus an amount of the
  player's color, of the skin and of the hair, and the game adds them up.
- Every face is a mouth on a bone of its own, and the game shows one at a time. A new face needs a
  mouth in `heads.py` and a name in `FSumoActing::MouthBone`.
- A new part needs an entry in `heads.py`, `bodies.py` or `shoes.py`, and one in `SumoLook.cpp`.
- `import_models.py` lists the values of the material that can change while the game runs.
