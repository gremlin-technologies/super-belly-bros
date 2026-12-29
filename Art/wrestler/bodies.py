"""The bodies: a big belly, arms and legs, and what they wear.

The clothes are the belly's own shape a little further out, so they fit at rest and follow when
it swells. Every body has the player's color on it where it shows from above.
"""
import numpy as np

from wrestler.model import BELLY, ELBOW, GOLD, PAPER, SHOULDER, Model, add_limb_bones, arms, belly_shapes, body_weights, hands, legs, plaster, torso
from shared.shapes import ball, blend, cast, divide, egg, linear, onto, outward, overlap, sausage, sheet, skin, slope, smooth, tube, vec

LOW, HIGH, SIZE = (-104, -86, 0), (104, 56, 140), 1.8


def front(p):
    """1 in front, 0 behind."""
    return smooth(-p[..., 1], -15, 45)


def level(p, ahead, behind):
    """A height that differs between the front and the back."""
    return behind + (ahead - behind) * front(p)


def neck_hole(p, wide):
    return np.linalg.norm(p - vec(0, 3, 125), axis=-1) - wide


def shirt(p, off, ahead, behind, sleeve, neck=12.5):
    result = blend(torso(p), arms(p, 1.8, sleeve), 5) - off
    result = overlap(result, level(p, ahead, behind) - p[..., 2], 2)
    return overlap(result, -neck_hole(p, neck), 2)


def trousers(p, ahead=56, behind=75, off=2.2):
    result = blend(torso(p) - off, legs(p, off), 5)
    return overlap(result, p[..., 2] - level(p, ahead, behind), 2.5)


class Body:
    def __init__(self, thin):
        self.thin = thin
        self.model = Model()
        self.model.bone("belly", "spine", BELLY, (0, -35, 0))
        add_limb_bones(self.model, ("arms",))
        self.clothes = []
        self.outside = [torso]

    def add(self, shape, color, player=0.0, count=9000, rough=0.75, size=SIZE, hides=True, sleeves=True, low=LOW, high=HIGH, pattern=None, second=None, **more):
        """`second` is the other color, and how much of the player's, where the pattern is above 0."""
        points, faces = self.thin(*skin(shape, low, high, size), count)
        points = onto(shape, points, 2)
        if pattern:
            points, faces, side = divide(points, faces, pattern)
            color, player = (np.where(side.reshape(-1, *[1] * np.ndim(b)), b, a) for a, b in zip((color, player), second))
        self.model.add(
            (points, faces), color, body_weights(points, sleeves), player=player, rough=rough,
            normals=slope(shape, points), shapes=belly_shapes(points, body_weights(points, sleeves)), **more,
        )
        self.outside.append(shape)
        if hides:
            self.clothes.append((shape, sleeves))

    def add_small(self, mesh, color, **more):
        """Something small that stays where it's sewn on, without bending."""
        middle = mesh[0].mean(0)[None]
        count = len(mesh[0])
        weights = {bone: np.full(count, share[0]) for bone, share in body_weights(middle).items()}
        shapes = {name: np.repeat(move, count, 0) for name, move in belly_shapes(middle).items()}
        self.model.add(mesh, color, weights, shapes=shapes, **more)

    def on_belly(self, aside, height, off=0.0):
        aside, height = np.broadcast_arrays(np.atleast_1d(aside).astype(float), np.atleast_1d(height).astype(float))
        hit = cast(torso, np.stack([aside, np.full(aside.shape, -130.0), height], -1), vec(0, 1, 0))
        return hit + slope(torso, hit) * off

    def navel(self):
        self.add_small(ball(self.on_belly(0, 80)[0] + vec(0, 0.7, 0), (3.6, 1.6, 4.4), 20), 0.0, skin=0.35)

    def add_damage(self):
        """Plasters for later, in front and on the back. Each kind has a shape that hides it under
        the skin, because they bend with the belly and can't hang on one bone."""
        outside = lambda points: np.min([shape(points) for shape in self.outside], 0)

        def stick(hide, aside, height, front, turn, long, wide, off=0.0):
            way = vec(0, -1 if front else 1, 0)
            spot = cast(outside, vec(aside, 130 * way[1], height)[None], -way)[0]
            out = slope(torso, spot[None])[0]
            middle = spot - 18 * out
            along = np.cos(turn) * np.cross(out, vec(0, 0, 1)) + np.sin(turn) * vec(0, 0, 1)

            def shapes(points):
                near = points - 2 * out
                moves = belly_shapes(near, body_weights(near, sleeves=False))
                moves[hide] = 0.98 * (middle - points)
                return moves

            plaster(self.model, outside, spot, out, along, long, wide, lambda points: body_weights(points, sleeves=False), shapes, off)

        # The first one is a single strip, and later come two big crosses.
        stick("no_strip", 25, 92, True, 0.6, 17, 4.6)
        stick("no_strip", -14, 88, False, -0.5, 16, 4.6)
        for turn, off in ((0.8, 0.0), (-0.8, 0.8)):
            stick("no_cross", -21, 84, True, turn, 23, 6.2, off)
            stick("no_cross", 11, 66, False, turn, 21, 6.0, off)

    def finish(self):
        """The skin comes last, without what the clothes cover."""
        self.add_damage()
        shape = lambda p: blend(blend(torso(p), arms(p, part=2.0), 5), hands(p), 3)
        points, faces = self.thin(*skin(shape, LOW, HIGH, 1.6), 13000)
        points = onto(shape, points, 2)
        covered = np.zeros(len(points), bool)
        weights = body_weights(points)
        on_arm = sum(share for bone, share in weights.items() if "arm" in bone) > 0.05
        for clothes, sleeves in self.clothes:
            # Raised arms come out of anything without sleeves.
            covered |= (clothes(points) < -1.2) & (sleeves | ~on_arm)
        faces = faces[~covered[faces].all(1)]
        used, faces = np.unique(faces, return_inverse=True)
        points, faces = points[used], faces.reshape(-1, 3)
        self.model.add(
            (points, faces), 0.0, body_weights(points), skin=1.0, normals=slope(shape, points), shapes=belly_shapes(points)
        )
        return self.model


def add_belly_shirt(body):
    # Too short a shirt, and striped trousers as in the drawing.
    def around_leg(p):
        left = np.where(p[:, 0] > 0, 1.0, -1.0)
        return np.sin(5 * np.arctan2((p[:, 0] - 20 * left) * left, -p[:, 1] + 1))

    body.add(lambda p: shirt(p, 2.4, 101, 74, 0.62), 0.0, 1.0)
    body.add(trousers, sleeves=False, color=PAPER, pattern=around_leg, second=(vec(0, 0, 0), 0.5))
    body.navel()


def add_overalls(body):
    # The shirt is white with a band of color on each sleeve, so nobody takes it for skin.
    def band(p):
        left = np.concatenate([np.abs(p[:, :1]), p[:, 1:]], -1)
        return (left - SHOULDER) @ (ELBOW - SHOULDER) / np.linalg.norm(ELBOW - SHOULDER) - 12

    def denim(p):
        up, aside = p[..., 2], np.abs(p[..., 0])
        both = blend(torso(p) - 4.4, legs(p, 2.8), 5)
        # In front it goes up to a bib.
        bib = np.maximum(np.maximum(aside - 26, up - 112), p[..., 1] + 8)
        straps = np.maximum(np.maximum(blend(torso(p), arms(p, 1.8, 0.3), 5) - 4.6, np.abs(aside - 17) - 3.6), 102 - up)
        return np.minimum(overlap(both, np.minimum(up - 90, bib), 2), straps)

    body.add(lambda p: shirt(p, 1.8, 80, 80, 0.62), vec(0.9, 0.9, 0.9), pattern=band, second=(vec(0, 0, 0), 1.0))
    body.add(denim, 0.0, 1.0, 12000, size=1.5, sleeves=False)
    for side in (1, -1):
        body.add_small(ball(body.on_belly(17 * side, 107, 5.2)[0], (3.4, 1.6, 3.4), 20), GOLD, rough=0.25)

    def pocket(p):
        cut = np.maximum(np.abs(p[..., 0]) - 15, np.abs(p[..., 2] - 82) - 9.5)
        return np.maximum(overlap(torso(p) - 6.0, cut, 2), p[..., 1])

    body.add(pocket, 0.0, 0.68, 1500, size=1.5, hides=False, low=(-24, -86, 66), high=(24, -40, 98))


def add_sailor(body):
    # Wide stripes, and still too short.
    body.add(
        lambda p: shirt(p, 2.4, 69, 63, 1.0), PAPER, count=12000,
        pattern=lambda p: np.sin((p[:, 2] + 3) * np.pi / 8.5), second=(vec(0, 0, 0), 1.0),
    )
    body.add(lambda p: trousers(p, 54, 73), linear("#39455f"), sleeves=False)


def add_puffer(body):
    def vest(p):
        up = p[..., 2]
        thick = 4.5 + 2.8 * np.abs(np.sin((up - 70) * np.pi / 13.5)) ** 0.6
        result = overlap(torso(p) - thick, level(p, 90, 70) - up, 5)
        result = overlap(result, -neck_hole(p, 16.5), 3)
        left = np.concatenate([np.abs(p[..., :1]), p[..., 1:]], -1)
        result = overlap(result, 11.5 - np.linalg.norm(left - (SHOULDER + 0.25 * (ELBOW - SHOULDER)), axis=-1), 3)
        gap = np.where(p[..., 1] < 0, 1.2 - np.abs(p[..., 0]), -90.0)
        return overlap(result, gap, 2)

    body.add(lambda p: shirt(p, 1.6, 95, 76, 0.5, 11.5), PAPER)
    body.add(vest, 0.0, 1.0, 12000, rough=0.35, size=1.5, sleeves=False)
    body.add(trousers, sleeves=False, color=linear("#d8c9a5"))
    body.navel()


def add_tutu(body):
    # A bathing suit with three rows of ruffles.
    def suit(p):
        result = blend(blend(torso(p), arms(p, 0, 0.4), 5) - 2.4, legs(p, 1.4), 5)
        result = overlap(result, 38 - p[..., 2], 2)
        aside = np.abs(p[..., 0])
        straps = np.maximum(np.abs(aside - 18) - 4.5, p[..., 2] - 135)
        return overlap(result, np.minimum(p[..., 2] - 100, straps), 2)

    body.add(suit, 0.0, 1.0, 9000, sleeves=False)
    around, turns = 120, np.linspace(0, 2 * np.pi, 120, endpoint=False)
    out = np.stack([np.sin(turns), -np.cos(turns), 0 * turns], -1)
    for row, (height, far) in enumerate(((60, 15), (54, 18), (48, 19))):
        start = 130 * out + vec(0, -6, 0)
        start[:, 2] = height + 5 * np.cos(turns)
        root = cast(torso, start, -out)
        rows = []
        # Out along the top and back along the bottom, wavier toward the edge.
        for share, thick in [(-0.1, 0.5), (0.25, 0.6), (0.5, 0.7), (0.75, 0.8), (1.0, 0.6), (1.03, 0.0), (1.0, -0.6), (0.75, -0.8), (0.5, -0.7), (0.25, -0.6), (-0.1, -0.5)]:
            wave = 3.4 * max(share, 0) * np.cos(15 * turns + row)
            rows.append(root + out * far * share + vec(0, 0, 1) * (wave - 5.5 * max(share, 0) ** 2 + thick)[:, None])
        points = np.concatenate(rows)
        faces = outward(points - vec(0, 0, height), sheet(len(rows), around, True))
        near = np.tile(root, (len(rows), 1))
        light = 0.55 * (row % 2)
        body.model.add(
            (points, faces), PAPER * light, body_weights(near), player=1 - light, rough=0.7, shapes=belly_shapes(near)
        )


def add_robe(body):
    # A bathrobe that doesn't quite close.
    def robe(p):
        up, aside = p[..., 2], np.abs(p[..., 0])
        result = blend(torso(p), arms(p, 3.2, 1.25), 6) - 3.2
        skirt = egg(p, (0, -14, 58), (56, 57, 46))
        result = blend(result, overlap(skirt, up - 70, 4), 8)
        result = overlap(result, 26 + 3 * front(p) - up, 3)
        result = overlap(result, -neck_hole(p, 14), 3)
        # Open in front, narrowest at the belt.
        gap = np.where(p[..., 1] < -5, 5 + 0.0075 * (up - 76) ** 2 - aside, -90.0)
        return overlap(result, gap, 3)

    body.add(robe, 0.0, 1.0, 12000, rough=0.95)
    body.add(lambda p: overlap(blend(torso(p) - 1.6, legs(p, 5), 6), np.maximum(p[..., 2] - level(p, 60, 74), 26 - p[..., 2]), 2), PAPER)
    turns = np.linspace(0, 2 * np.pi, 72, endpoint=False)
    out = np.stack([np.sin(turns), -np.cos(turns), 0 * turns], -1)
    start = 130 * out
    start[:, 2] = 76
    belt = cast(torso, start, -out) + 5.0 * out
    mesh = tube(belt, 2.6, 10, closed=True)
    body.model.add(mesh, GOLD, body_weights(mesh[0], sleeves=False), rough=0.8, shapes=belly_shapes(mesh[0], body_weights(mesh[0], sleeves=False)))
    knot = belt[0]
    body.add_small(ball(knot - vec(0, 2, 0), (4.4, 3.6, 4.2), 16), GOLD, rough=0.8)
    for side in (1, -1):
        loop = knot + vec(0, -2, 0, 6 * side, -3, 5, 13 * side, -2, 5, 14 * side, -1, 0, 7 * side, -2, -2, 0, -2, 0).reshape(6, 3)
        body.add_small(tube(loop, 1.9, 8), GOLD, rough=0.8)
        tail = knot + vec(0, -2, 0, 3 * side, -2.5, -7, 6 * side, -1, -15, 7 * side, 1.5, -22).reshape(4, 3)
        body.add_small(tube(tail, 2.0, 8), GOLD, rough=0.8)


BODIES = {
    "BellyShirt": add_belly_shirt,
    "Overalls": add_overalls,
    "Sailor": add_sailor,
    "Puffer": add_puffer,
    "Tutu": add_tutu,
    "Robe": add_robe,
}


def build(name, thin):
    body = Body(thin)
    BODIES[name](body)
    return body.finish()
