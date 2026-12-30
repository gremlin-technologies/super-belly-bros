"""Floors that grow and shrink with the ring.

The core decides how big the ring is, and it changes during a round. So the edge of a floor has a
shape called `wide` that moves it out without changing it, and the game turns that up until the edge
is where wrestlers fall. What's drawn on the floor hangs on bones, one for each distance from the
middle, and the game tucks away what the ring has no room for. SumoStage.cpp has these numbers too.
"""
import numpy as np

from shared.shapes import sheet, tube, vec

# The radius of a floor as it's built, and how much further out `wide` moves the edge.
HOME, REACH = 60.0, 900.0
# Each band of drawings is this wide, and the first one starts in the middle.
BAND = 90.0
BANDS = 7


def outward_by(points, far):
    """Straight away from the middle."""
    flat = points * vec(1, 1, 0)
    return far * flat / np.maximum(np.linalg.norm(flat, axis=1, keepdims=True), 1e-9)


def add_bones(parts):
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    for band in range(BANDS):
        parts.bone(f"band_{band}", "root", (0, 0, 0), (0, 0, 15))


def add_edge(parts, profile, color, around=288, wave=None, middle=False, **more):
    """A strip all around, from (how far past the edge, how high) spots, from the top of the floor down.
    With `middle` it also closes the floor inside of the first spot."""
    turns = np.linspace(0.0, 2.0 * np.pi, around, endpoint=False)
    ways = np.stack([np.cos(turns), np.sin(turns), 0.0 * turns], -1)
    more_out = 0.0 * turns if wave is None else wave(turns)
    points = np.concatenate([ways * (HOME + out + (out > -20) * more_out)[:, None] + vec(0, 0, high) for out, high in profile])
    faces = sheet(len(profile), around, True)
    if middle:
        spot = len(points)
        points = np.concatenate([points, [[0.0, 0.0, profile[0][1]]]])
        faces = np.concatenate([faces, [(spot, i, (i + 1) % around) for i in range(around)]])
    parts.add((points, faces), color(points) if callable(color) else color, "root", shapes={"wide": outward_by(points, REACH)}, **more)


def add_line(parts, band, path, radius, color, closed=False, flat=0.5, rough=0.8):
    """Something drawn on the floor. It's low, so nobody's feet sink in."""
    points, faces = tube(path, radius, 6, closed=closed)
    points = points * vec(1, 1, flat)
    parts.add((points, faces), color, f"band_{band}", rough=rough)


def circle(radius, middle=(0.0, 0.0), count=96, wave=0.0, waves=0):
    turns = np.linspace(0.0, 2.0 * np.pi, count, endpoint=False)
    far = radius + wave * np.sin(waves * turns)
    return np.stack([middle[0] + far * np.cos(turns), middle[1] + far * np.sin(turns), 0.0 * turns], -1)
