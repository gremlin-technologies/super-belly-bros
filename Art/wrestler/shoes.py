"""The shoes. Each one is built for the left foot, with the toes to the front, and then turned
outward and mirrored. Nothing in them bends."""
import numpy as np

from wrestler.model import ANKLE, GOLD, INK, PAPER, Model, add_limb_bones
from shared.shapes import ball, blend, box, cast, divide, egg, linear, onto, overlap, sausage, skin, slope, smooth, strand, tube, vec

TOES_OUT = np.radians(14)
TURN = np.array([[np.cos(TOES_OUT), -np.sin(TOES_OUT), 0], [np.sin(TOES_OUT), np.cos(TOES_OUT), 0], [0, 0, 1]])


def upper(p):
    """The foot itself, up to the ankle."""
    return blend(egg(p, (0, -7.5, 8.5), (12.2, 19, 10)), sausage(p, (0, 5, 9), (0, 5, 18), 10, 9.4), 6)


def sole(p, wide, long, height):
    flat = (np.sqrt((p[..., 0] / wide) ** 2 + ((p[..., 1] + 5.8) / long) ** 2) - 1) * wide
    return overlap(flat, np.abs(p[..., 2] - height) - height, 2.2)


class Shoe:
    def __init__(self, thin):
        self.thin = thin
        self.model = Model()
        add_limb_bones(self.model, ())

    def mesh(self, mesh, color, normals=None, **more):
        for side, name in ((1, "l"), (-1, "r")):
            flip = vec(side, 1, 1)
            place = lambda ways: ways @ TURN.T * flip
            start = (ANKLE * vec(1, 1, 0) - TURN @ vec(0, 5, 0)) * flip
            self.model.add(
                (place(mesh[0]) + start, mesh[1][:, ::side]), color, f"foot_{name}",
                normals=None if normals is None else place(normals), **more,
            )

    def add(self, shape, color, player=0.0, count=1500, size=1.1, pattern=None, second=None, **more):
        """`second` is the other color, and how much of the player's, where the pattern is above 0."""
        points, faces = self.thin(*skin(shape, (-24, -62, -2), (24, 24, 44), size), count)
        points = onto(shape, points, 2)
        if pattern:
            points, faces, side = divide(points, faces, pattern)
            color, player = (np.where(side.reshape(-1, *[1] * np.ndim(b)), b, a) for a, b in zip((color, player), second))
        elif callable(color):
            color = color(points)
        self.mesh((points, faces), color, slope(shape, points), player=player, **more)

    def on_top(self, shape, aside, ahead):
        aside, ahead = np.broadcast_arrays(np.atleast_1d(aside).astype(float), np.atleast_1d(ahead).astype(float))
        return cast(shape, np.stack([aside, -ahead, np.full(aside.shape, 60.0)], -1), vec(0, 0, -1))


def add_boots(shoe):
    dark = linear("#2a2433")
    shoe.add(lambda p: overlap(upper(p) - 1.2, 4.5 - p[..., 2], 1.5), dark, rough=0.18)
    shoe.add(lambda p: sole(p, 13.7, 21.2, 3.6), linear("#15121b"), rough=0.4)
    turns = np.linspace(0, 2 * np.pi, 32, endpoint=False)
    shoe.mesh(tube(np.stack([10.6 * np.cos(turns), 5 + 10.6 * np.sin(turns), np.full(32, 20.0)], -1), 2.4, 8, closed=True), linear("#5a5268"), rough=0.4)


def add_sneakers(shoe):
    shape = lambda p: overlap(upper(p) - 0.8, 4.5 - p[..., 2], 1.5)
    shoe.add(shape, vec(0, 0, 0), 1.0, rough=0.6, pattern=lambda p: -p[:, 1] - 16.5, second=(PAPER, 0.0))
    shoe.add(lambda p: sole(p, 13.2, 20.5, 3.4), PAPER, rough=0.4, pattern=lambda p: 0.9 - np.abs(p[:, 2] - 4.2), second=(vec(0, 0, 0), 1.0))
    for place in range(3):
        across = np.linspace(-5, 5, 9)
        shoe.mesh(tube(shoe.on_top(shape, across, 13.5 - 4.5 * place), 1.1, 8), PAPER, rough=0.6)


def add_claws(shoe):
    fur = linear("#6fcf6a")

    def shape(p):
        lumps = 0.7 * np.sin(0.95 * p[..., 0]) * np.sin(0.85 * p[..., 1]) * np.sin(0.9 * p[..., 2])
        foot = blend(egg(p, (0, -7, 8.5), (15, 20, 10)), sausage(p, (0, 5, 9), (0, 5, 18), 11.8, 11.2), 5)
        return overlap(foot + lumps, 0.4 - p[..., 2], 1)

    shoe.add(shape, lambda p: fur * (0.75 + 0.35 * smooth(p[:, 2], 0, 15))[:, None], 0.0, 4000, rough=0.85)
    for aside in (-8.5, 0, 8.5):
        back = 0.35 * abs(aside)
        knots = [(aside, -21.5 + back, 5.5), (1.1 * aside, -28.5 + back, 5), (1.12 * aside, -33 + back, 2.2)]
        shoe.add(lambda p: strand(p, knots, [4, 3, 0.7]), linear("#fff6dc"), count=300, size=0.8, rough=0.3)


def add_flippers(shoe):
    yellow, orange = linear("#ffcf33"), linear("#ff8a1f")

    def fin(p):
        share = np.clip((-p[..., 1] - 5) / 42, 0, 1)
        edge = np.abs(p[..., 0]) - (8.5 + 11.5 * share)
        thick = 3.0 + 1.2 * np.cos(0.6 * p[..., 0]) * share
        flat = overlap(edge, np.maximum(-p[..., 1] - 47 - 3 * np.cos(0.3 * p[..., 0]), p[..., 1] - 10), 3)
        return overlap(flat, np.abs(p[..., 2] - 2.6) - 0.75 * thick, 1.2)

    shape = lambda p: blend(fin(p), overlap(upper(p), 2 - p[..., 2], 1), 2)
    strap = lambda p: np.minimum(p[:, 2] - 8.5, p[:, 1] + 16)
    shoe.add(shape, yellow, 0.0, 4000, rough=0.25, pattern=strap, second=(orange, 0.0))


def add_bunnies(shoe):
    fluff, pink = linear("#fbeef2"), linear("#f58aa8")
    shape = lambda p: overlap(blend(egg(p, (0, -8, 9), (14.5, 21, 11)), sausage(p, (0, 5, 9), (0, 5, 16), 12, 11.5), 5), 0.3 - p[..., 2], 1)
    shoe.add(shape, fluff, 0.0, 2500, rough=0.95)
    for side in (1, -1):
        knots = [(5.5 * side, -14, 17), (7 * side, -11, 27), (9.5 * side, -6 - 5 * (side < 0), 36 - 5 * (side < 0))]
        ear = lambda p: strand(p, knots, [2.8, 4.2, 2.6], 2)
        shoe.add(ear, lambda p: np.where((slope(ear, p)[:, 1] < -0.80)[:, None], pink, fluff), 0.0, 900, rough=0.9)
        eye = cast(shape, vec(5.2 * side, -60, 12)[None], vec(0, 1, 0)[None])[0]
        shoe.mesh(ball(eye, (1.7, 1.2, 2.1), 14), INK, rough=0.15)
    nose = cast(shape, vec(0, -60, 9)[None], vec(0, 1, 0)[None])[0]
    shoe.mesh(ball(nose, (2.2, 1.8, 1.6), 14), pink, rough=0.4)


def add_skates(shoe):
    shape = lambda p: overlap(upper(p - vec(0, 0, 6)) - 0.8, 9 - p[..., 2], 1.5)
    shoe.add(shape, PAPER, 0.0, 2000, rough=0.35)
    shoe.add(lambda p: box(p, (0, -6, 9), (8.5, 21, 1.8), 1.5), linear("#8a90a0"), 0.0, 500, rough=0.3)
    front = np.stack([vec(0, 1, 0), vec(0, 0, 1), vec(1, 0, 0)], -1)
    for ahead in (-19, 6):
        for side in (1, -1):
            # Round wheels, a little fat.
            shoe.mesh(ball((9 * side, ahead, 5), (5, 5, 3.6), 20, front), 0.0, player=1.0, rough=0.4)
            shoe.mesh(ball((11.2 * side, ahead, 5), (2, 2, 2), 12, front), GOLD, rough=0.25)
    for place in range(3):
        across = np.linspace(-5, 5, 9)
        shoe.mesh(tube(shoe.on_top(shape, across, 13.5 - 4.5 * place), 1.1, 8), 0.0, player=1.0, rough=0.6)


SHOES = {
    "Boots": add_boots,
    "Sneakers": add_sneakers,
    "Claws": add_claws,
    "Flippers": add_flippers,
    "Bunnies": add_bunnies,
    "Skates": add_skates,
}


def build(name, thin):
    shoe = Shoe(thin)
    SHOES[name](shoe)
    return shoe.model
