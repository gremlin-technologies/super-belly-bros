"""The words that pop up when bellies meet: flat, like ink and marker on paper.

Every word is a paper cutout that the game holds up to the camera. Each letter is a few strokes of
a fat pen, on a grid 10 tall. A layer lies a hair in front of the one before it, so nothing
flickers. The game shows them without any light or shadow.
"""
import numpy as np

from shared.parts import Parts
from shared.shapes import linear, vec

INK = linear("#1c1420")
PAPER = linear("#fffaf0")
LAYER = 0.35

# Strokes from the top down where a hand would draw them.
LETTERS = {
    "A": (9.0, [[(0, 0), (4.6, 10.2)], [(4.6, 10.2), (8.8, -0.2)], [(1.8, 3.4), (7.2, 3.6)]]),
    "B": (8.0, [[(0.4, 10), (0, 0)], [(0.3, 9.8), (5, 9.6), (6.4, 7.7), (4.6, 5.6), (0.4, 5.3)], [(2, 5.4), (6, 5), (7.6, 2.7), (5.8, 0.4), (0.1, 0.1)]]),
    "E": (7.0, [[(0.3, 10), (0, 0)], [(0.3, 9.9), (6.6, 10.2)], [(0.2, 5.2), (5.4, 5.2)], [(0, 0.1), (6.9, -0.2)]]),
    "H": (8.6, [[(0.2, 10), (0, 0)], [(8, 10.3), (8.3, 0.1)], [(0.2, 4.9), (8.1, 5.3)]]),
    "K": (8.2, [[(0.2, 10), (0, 0)], [(7.4, 10.2), (0.6, 4.4)], [(2.6, 6), (8, -0.1)]]),
    "L": (6.6, [[(0.3, 10), (0, 0.1)], [(0, 0.1), (6.4, 0)]]),
    "M": (11.0, [[(0, 0), (1.3, 10)], [(1.3, 10), (5.4, 3.2)], [(5.4, 3.2), (9.4, 10.2)], [(9.4, 10.2), (10.8, 0)]]),
    "N": (8.6, [[(0, 0), (0.3, 10)], [(0.3, 10), (8, 0)], [(8, 0), (8.4, 10.2)]]),
    "O": (9.0, [[(4.5, 10), (1.4, 8.8), (0, 5.2), (1.2, 1.4), (4.4, 0), (7.6, 1.3), (9, 5), (7.7, 8.7), (4.5, 10)]]),
    "P": (7.6, [[(0.4, 10), (0, 0)], [(0.3, 9.8), (5.2, 9.6), (7.2, 7.2), (5.2, 4.6), (0.3, 4.3)]]),
    "R": (8.0, [[(0.4, 10), (0, 0)], [(0.3, 9.8), (5.2, 9.6), (7, 7.4), (5, 5), (0.3, 4.7)], [(3.2, 4.8), (7.8, -0.1)]]),
    "U": (8.6, [[(0, 10.2), (0.2, 3.6), (1.8, 0.6), (4.3, 0), (6.8, 0.7), (8.3, 3.6), (8.6, 10)]]),
    "W": (12.4, [[(0, 10.2), (2.6, 0)], [(2.6, 0), (6.1, 7)], [(6.1, 7), (9.6, 0)], [(9.6, 0), (12.4, 10.2)]]),
    "!": (2.6, [[(1.6, 10.6), (0.9, 3.6)], [(0.6, 0.3), (0.65, 0.2)]]),
}

# What it says, the color of the paper and of its edge, and how many points the burst has. The
# gentle ones have none and get a soft cloud.
WORDS = {
    "Boop": dict(text="BOOP", fill="#ff9ec4", edge="#ffffff", points=0),
    "Bop": dict(text="BOP!", fill="#7fd8ff", edge="#ffffff", points=0),
    "Bam": dict(text="BAM!", fill="#ffd23f", edge="#ff7a2f", points=11),
    "Bonk": dict(text="BONK", fill="#8fe388", edge="#ffffff", points=12),
    "Whap": dict(text="WHAP!", fill="#ffb03b", edge="#e8443a", points=13),
    "Wham": dict(text="WHAM!", fill="#ffe14d", edge="#e8332a", points=14),
    "Kerplunk": dict(text="KERPLUNK", fill="#79c7f7", edge="#2f5fd0", points=17),
}


class Drawing:
    def __init__(self):
        self.parts = Parts()
        self.parts.bone("root", None, (0, 0, 0), (0, 0, 15))
        self.depth = 0.0

    def add(self, points, faces, color):
        """A flat shape in front of everything before it. It faces -Y."""
        points = np.stack([points[:, 0], np.full(len(points), -self.depth), points[:, 1]], -1)
        a, b, c = (points[faces[:, i]] for i in range(3))
        turned = np.cross(b - a, c - a)[:, 1] > 0
        faces = np.where(turned[:, None], faces[:, ::-1], faces)
        color = linear(color) if isinstance(color, str) else color
        self.parts.add((points, faces), color, "root", normals=np.broadcast_to(vec(0, -1, 0), points.shape))
        self.depth += LAYER

    def blob(self, outline, color):
        """Filled in from the middle, for any shape whose edge can be seen from there."""
        count = len(outline)
        faces = np.stack([np.full(count, count), np.arange(count), (np.arange(count) + 1) % count], -1)
        self.add(np.concatenate([outline, [[0.0, 0.0]]]), faces, color)

    def strokes(self, lines, width, color):
        """Pen lines with round ends. The parts of a line overlap, all on the same layer."""
        points, faces, start = [], [], 0
        turns = np.linspace(0, 2 * np.pi, 14, endpoint=False)
        for line in lines:
            for a, b in zip(line[:-1], line[1:]):
                way = (b - a) / max(np.linalg.norm(b - a), 1e-6)
                aside = np.array([-way[1], way[0]]) * width
                points.append(np.array([a - aside, a + aside, b + aside, b - aside]))
                faces.append(np.array([(0, 1, 2), (0, 2, 3)]) + start)
                start += 4
            for spot in line:
                points.append(np.concatenate([[spot], spot + width * np.stack([np.cos(turns), np.sin(turns)], -1)]))
                faces.append(np.array([(0, i + 1, (i + 1) % 14 + 1) for i in range(14)]) + start)
                start += 15
        self.add(np.concatenate(points), np.concatenate(faces), color)


def build(name):
    look = WORDS[name]
    text = look["text"]
    rng = np.random.RandomState(sum(map(ord, text)))

    # The letters jump up and down a little, and grow toward the middle.
    letters, reach = [], 0.0
    for index, letter in enumerate(text):
        wide, lines = LETTERS[letter]
        size = 1.0 + 0.16 * np.sin(np.pi * (index + 0.5) / len(text)) + 0.10 * (rng.rand() - 0.5)
        tilt = np.radians(7 * (-1) ** index * (0.4 + 0.6 * rng.rand()))
        turn = np.array([[np.cos(tilt), -np.sin(tilt)], [np.sin(tilt), np.cos(tilt)]])
        middle = np.array([wide / 2, 5.0])
        hop = 0.9 * (-1) ** index
        for line in lines:
            line = (np.array(line, float) - middle) * size @ turn.T
            letters.append(line + np.array([reach + 0.5 * wide * size, hop]))
        reach += wide * size + 3.4
    # The whole word climbs a little to the right.
    rise = lambda line: line + np.stack([0 * line[:, 0], 0.07 * (line[:, 0] - reach / 2)], -1)
    letters = [round_off(rise(line)) - np.array([(reach - 3.4) / 2, 0]) for line in letters]
    half = np.array([(reach - 3.4) / 2, 6.5])

    paper = Drawing()
    if look["points"]:
        count = 2 * look["points"]
        turns = np.linspace(0, 2 * np.pi, count, endpoint=False) + 0.1
        far = np.where(np.arange(count) % 2 == 0, 6.5 + 3.5 * rng.rand(count), 0.6 + 0.8 * rng.rand(count))
    else:
        # A soft cloud for the gentle ones.
        turns = np.linspace(0, 2 * np.pi, 120, endpoint=False)
        far = 0.2 + 1.8 * np.abs(np.sin(4.5 * turns))
    # An oval around the letters, and the points stand out from it.
    around = np.stack([np.cos(turns), np.sin(turns)], -1)
    shape = around * (half * np.array([1.22, 1.45]) + np.array([1.5, 0.5])) + around * far[:, None]
    grown = lambda by: shape * (1 + by / np.linalg.norm(shape, axis=1, keepdims=True))
    paper.blob(grown(2.6) + np.array([1.3, -1.5]), INK)
    paper.blob(grown(2.2), INK)
    paper.blob(grown(1.3), look["edge"])
    paper.blob(grown(-0.9) if look["points"] else grown(0.2), INK)
    paper.blob(grown(-1.6) if look["points"] else grown(-0.3), look["fill"])
    # Marker strokes across the fill, where a marker would leave them.
    paper.strokes(hatching(grown(-3.0)), 0.32, 0.72 * linear(look["fill"]))
    shifted = [line + np.array([0.7, -0.8]) for line in letters]
    paper.strokes(shifted, 1.95, INK)
    paper.strokes(letters, 1.85, INK)
    paper.strokes(letters, 1.05, PAPER)
    # In centimeters: 10 on the grid is 34.
    for part in paper.parts:
        part["points"] = part["points"] * vec(3.4, 1, 3.4)
    return paper.parts


def round_off(line):
    """More points on a bent line, on a softer curve."""
    if len(line) < 3:
        return line
    closed = np.allclose(line[0], line[-1])
    for _ in range(2):
        cut = np.concatenate([[0.75 * a + 0.25 * b, 0.25 * a + 0.75 * b] for a, b in zip(line[:-1], line[1:])])
        line = np.concatenate([cut, cut[:1]]) if closed else np.concatenate([line[:1], cut[1:-1], line[-1:]])
    return line


def hatching(outline):
    """Slanted lines in the lower right of a shape."""
    lines, radius = [], np.linalg.norm(outline, axis=1)
    turns = np.unwrap(np.arctan2(outline[:, 1], outline[:, 0]))
    inside = lambda p: np.linalg.norm(p) < np.interp(np.arctan2(p[1], p[0]) % (2 * np.pi), turns, radius, period=2 * np.pi)
    wide, tall = outline.max(0)
    for step in range(16):
        start = np.array([wide * (0.98 - 0.075 * step), -tall])
        spots = [start + np.array([1.0, 1.15]) * t for t in np.linspace(0, tall * (0.8 - 0.02 * step), 24)]
        spots = [spot for spot in spots if inside(spot)]
        if len(spots) > 3:
            lines.append(np.array([spots[0], spots[-1]]))
    return lines
