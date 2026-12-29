# Art

Blender scripts. They are the source: change a number, and the next build has the new model.
The exports go to `Art/out` and are never committed.

| Where | What's in it |
| --- | --- |
| `make_models.py` | Builds and exports every model, and stops when one is inside out |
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
