"""The ring on the floor that says whose wrestler stands there."""
import numpy as np

from shared.parts import Parts
from shared.shapes import sheet

RADIUS, WIDTH, HEIGHT = 66.0, 6.0, 1.6


def build():
    parts = Parts()
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    around = 72
    turns = np.linspace(0, 2 * np.pi, around, endpoint=False)
    # Its cross-section, a low hill. The bottom is open, where nobody sees it.
    rows = [(-WIDTH, 0), (-0.7 * WIDTH, 0.8 * HEIGHT), (0, HEIGHT), (0.7 * WIDTH, 0.8 * HEIGHT), (WIDTH, 0)]
    points = np.concatenate(
        [np.stack([(RADIUS + out) * np.cos(turns), (RADIUS + out) * np.sin(turns), np.full(around, up)], -1) for out, up in rows]
    )
    faces = sheet(len(rows), around, True)
    a, b, c = (points[faces[:, i]] for i in range(3))
    faces = faces if np.cross(b - a, c - a)[:, 2].sum() > 0 else faces[:, ::-1]
    normals = np.zeros_like(points)
    normals[:, 2] = 1.0
    parts.add((points, faces), 0.0, "root", player=1.0, rough=0.6, normals=normals)
    return parts
