# Art

Blender scripts. They are the source: change a number, and the next build has the new model.
The exports go to `Art/out` and are never committed. What `screen/` draws is, because no build makes it.

| Where | What's in it |
| --- | --- |
| `make_models.py` | Builds and exports every model, and stops when one is inside out |
| `wrestler/` | Heads, bodies and shoes. `model.py` has what they share: the joints and the belly |
| `arena/` | The arenas. `floor.py` has what makes a floor grow and shrink with the ring |
| `words/` | The words that pop up on a hit |
| `screen/` | The letters, bursts and clock on the screen. It draws pictures, not models, and its files are in `Game/Content/Screen` |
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

## Rules for the screen

- `screen/draw_screen.py` draws every picture and the font. Run it after a change and commit what it
  writes. With `--check` it only says whether the files are up to date.
- A new letter goes in `LETTERS` in `screen/letters.py`, or in `words/words.py` when a hit word needs it
  too.
- A new picture needs a name in `FSumoInk`.

## Rules for an arena

- An arena is a `Floor`, an `Edge`, a `Place`, a `Bench` and whatever only that one has, like `Glass`.
  `SumoStage.cpp` puts them together, and has the few sizes it needs from the scripts.
- The ring gets bigger with more players and smaller during a round. So a `Floor` is bigger than any ring, and
  its material cuts it off. The `Edge` stands under the cut: as it was made, or broken. `floor.py` explains it,
  and the test `Sumo.Arena` compares it with where wrestlers fall.
- What's drawn or pressed into a floor stays where it is when the ring breaks. Leave room for the edge of the
  rings for two, three and four players.
- The stamp on the cookie is ours, one pattern that runs all over it. Don't copy a real one.
- The crowd in the hall is made from the wrestlers' own heads, with far fewer triangles.
- Whoever watches hangs on the bones `fan_0` to `fan_5` or `crowd_0` to `crowd_7`, and those jump.
- Keep the crowd dimmer than the wrestlers. Everyone has to find their own from the couch.
- No star in a circle, on any ring.

## Rules for a wrestler

- Any head has to go with any body and any shoes. They only meet at the joints in `wrestler/model.py`,
  which `SumoActing.cpp` has too. The test `Sumo.Wrestler` compares them.
- No part knows what a player picked. A point has a color of its own, plus an amount of the
  player's color, of the skin and of the hair, and the game adds them up.
- Every face is a mouth on a bone of its own, and the game shows one at a time. A new face needs a
  mouth in `heads.py` and a name in `FSumoActing::MouthBone`.
- A new part needs an entry in `heads.py`, `bodies.py` or `shoes.py`, and one in `SumoLook.cpp`.
- `import_models.py` lists the values of the material that can change while the game runs.
