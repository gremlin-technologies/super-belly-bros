"""Floors that fit any ring, and break.

The core decides how big the ring is, and it gets smaller during a round. So a floor is two models:

- `Floor` is the top of it, bigger than any ring. Each point knows how far from the middle it is, in
  `skin`, which a floor has no other use for, and the material cuts away what's too far out, or too
  near. The cut isn't quite round, so it looks broken.
- `Edge` is what stands under that cut. It has the edge as it was made, on the bone `rim`, and the
  same edge broken off, on the bone `wall`. The game shows one of them and tucks the other away. Its
  shape `wide` moves it out to where wrestlers fall.

SumoStage.cpp puts them together, and has the numbers up here too.
"""
import numpy as np

from shared.shapes import sheet, smooth, vec

# The radius of an edge as it's built, and how much further out `wide` moves it.
HOME, REACH = 60.0, 900.0
# A point 1000 centimeters from the middle has 1 in `skin`.
FAR = 1000.0
# How far the top goes, and how many points it has around, like the broken edge.
WHOLE, AROUND = 690.0, 240
# How far in from the edge the top of a rim starts.
RIM = 54.0


def zigzag(turns):
    return 2.0 / np.pi * np.arcsin(np.sin(turns))


def jag(turns):
    """How far a break is from a true circle, in this direction."""
    return 2.6 * zigzag(9 * turns + 1) + 2.0 * zigzag(23 * turns) + 1.4 * zigzag(40 * turns + 2)


def how_far(points):
    """For `skin`: where a break has to be to go through this point."""
    return (np.hypot(points[:, 0], points[:, 1]) - jag(np.arctan2(points[:, 1], points[:, 0]))) / FAR


def add_top(parts, high, color, rough):
    """The top itself, without anything on it."""
    turns = np.linspace(0.0, 2.0 * np.pi, AROUND, endpoint=False)
    radii = np.linspace(WHOLE, WHOLE / 9, 9)
    points = np.concatenate([np.stack([far * np.cos(turns), far * np.sin(turns), 0 * turns + high], -1) for far in radii] + [[[0.0, 0.0, high]]])
    middle = len(points) - 1
    faces = np.concatenate([sheet(len(radii), AROUND, True), [(middle, middle - AROUND + i, middle - AROUND + (i + 1) % AROUND) for i in range(AROUND)]])
    a, b, c = (points[faces[:, corner]] for corner in range(3))
    under = np.cross(b - a, c - a)[:, 2] < 0
    faces[under] = faces[under][:, ::-1]
    # Right in the middle every direction meets, and nothing ever breaks there.
    parts.add((points, faces), color, "root", skin=np.maximum(how_far(points), 0.0), rough=rough, normals=np.broadcast_to(vec(0, 0, 1), points.shape))


def add_edge_bones(parts):
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    parts.bone("rim", "root", (0, 0, 0), (0, 0, 15))
    parts.bone("wall", "root", (0, 0, 0), (0, 0, 15))


def outward_by(points, far):
    """Straight away from the middle."""
    flat = points * vec(1, 1, 0)
    return far * flat / np.maximum(np.linalg.norm(flat, axis=1, keepdims=True), 1e-9)


def add_edge(parts, bone, profile, color, around=AROUND, wave=None, crumbly=0.0, **more):
    """A strip all around, from (how far past the edge, how high) spots, from the top down."""
    turns = np.linspace(0.0, 2.0 * np.pi, around, endpoint=False)
    ways = np.stack([np.cos(turns), np.sin(turns), 0.0 * turns], -1)
    more_out = 0.0 * turns if wave is None else wave(turns)
    rng = np.random.RandomState(7)
    rows = []
    for index, (out, high) in enumerate(profile):
        rough = crumbly * rng.uniform(-1, 1, around) * (index > 1)
        # Far in, it's round again.
        rows.append(ways * (HOME + out + more_out * smooth(out, -22, -8) + rough)[:, None] + vec(0, 0, high))
    points = np.concatenate(rows)
    parts.add((points, sheet(len(profile), around, True)), color(points) if callable(color) else color, bone, shapes={"wide": outward_by(points, REACH)}, **more)


def around_the_edge(points, turn, out, usual=430.0):
    """Puts something small on the edge: x is along it, y is outward."""
    angle = turn + points[:, 0] / usual
    far = HOME + out + points[:, 1]
    return np.stack([far * np.cos(angle), far * np.sin(angle), points[:, 2]], -1)
