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

    def add(self, mesh, color, weights, normals=None, shapes=None):
        """Weights are a bone's name, or shares by name. The color can be one, or one for each
        point. Shapes are how far each point goes for a shape the game can turn up and down."""
        points, faces = mesh
        count = len(points)
        if isinstance(weights, str):
            weights = {weights: 1.0}
        self.append(
            dict(
                points=points,
                faces=faces,
                normals=normals,
                color=np.broadcast_to(color, (count, 3)),
                weights={bone: np.broadcast_to(share, count) for bone, share in weights.items()},
                shapes=shapes or {},
            )
        )
