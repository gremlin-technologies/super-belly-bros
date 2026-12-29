"""What every model script hands to make_models.py: bones, and meshes that hang on them.

Models are in centimeters, stand on zero and face -Y. Their left is +X.
"""
import numpy as np


class Parts(list):
    def __init__(self):
        super().__init__()
        self.bones = {}  # name: (parent, where it starts, where it points)

    def bone(self, name, parent, start, way):
        start = np.asarray(start, float)
        self.bones[name] = (parent, start, start + np.asarray(way, float))

    def add(
        self, mesh, color, weights, player=0.0, skin=0.0, hair=0.0, blush=0.0, rough=0.5, normals=None, shapes=None
    ):
        """Weights are a bone's name, or shares by name. Shapes are how far each point goes for a
        shape the game can turn up and down. All the others can be one value, or one for each point.

        A color of its own is all a point needs. What a player picks isn't known here, so it can
        also have an amount of the player's color, of the skin and of the hair, and the game adds
        them up. Blush makes the skin there a little redder."""
        points, faces = mesh
        count = len(points)
        if isinstance(weights, str):
            weights = {weights: 1.0}
        each = lambda values: np.broadcast_to(values, count).astype(float)
        self.append(
            dict(
                points=points,
                faces=faces,
                normals=normals,
                color=np.broadcast_to(color, (count, 3)),
                player=each(player),
                skin=each(skin),
                hair=each(hair),
                blush=each(blush),
                rough=each(rough),
                weights={bone: each(share) for bone, share in weights.items()},
                shapes=shapes or {},
            )
        )
