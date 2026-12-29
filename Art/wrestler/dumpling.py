"""The dumpling: a round wrestler of soft dough, tied at the top with a cord.

Everything that makes the design is a number in here. The wrestler stands on zero, faces -Y and
is about 200 tall, in centimeters. Its left is +X.

No part knows the player's color. Every point has a base color plus an amount of the player's
color, and the game adds the two.
"""
import numpy as np

from shapes import (
    ball, blend, cast, egg, linear, onto, outward, sausage, sheet, shell, skin, slope, smooth, tube, vec,
)

DOUGH = linear("#fff3e0")
WARM = linear("#ffe6c4")
BLUSH = linear("#ff9d92")
INK = vec(0.035, 0.014, 0.016)
MOUTH = linear("#4b0f1c")
TOOTH = vec(0.92, 0.90, 0.84)
TONGUE = linear("#f0657a")
WHITE = vec(0.93, 0.93, 0.92)
BLACK = vec(0.012, 0.010, 0.014)

NECK = 96.0
EYE = 13.0
EYE_ASIDE, EYE_HEIGHT = 16.4, 147.5
PUPIL = 0.56 * EYE
MOUTH_HEIGHT = 125.5
SHOULDER, ELBOW, HAND = vec(42, -2, 110), vec(63, -4, 101), vec(80, -9, 87)
HIP, ANKLE = vec(25, 0, 46), vec(29, 1, 16)

# Every mouth: half its width, how far it opens up and down, how much the corners go up, how
# much it leans to one side, and what's in it.
MOUTHS = {
    "calm": dict(wide=9.5, corners=3.0),
    "smug": dict(wide=9.0, corners=2.2, lean=2.6),
    "pressed": dict(wide=6.5, corners=-1.8),
    "grit": dict(wide=15.5, up=7.0, down=7.5, corners=-3.0, teeth=6, cheeks=1.0),
    "worry": dict(wide=19.0, up=3.8, down=8.5, corners=-5.5, teeth=8, wave=1.2),
    "shock": dict(wide=11.5, up=10.0, down=13.0, lean=3.0, tongue="out"),
    "laugh": dict(wide=19.0, up=2.0, down=17.0, corners=5.5, top_teeth=5.5, tongue="in"),
    "mad": dict(wide=23.0, up=3.0, down=12.0, corners=8.5, teeth=8),
}


# --- The shape ------------------------------------------------------------------------


def torso(points, belly=1.0, flat=0.0):
    back = egg(points, (0, 2, 74), (60, 54, 52))
    radii = (56 * belly * (1 + 0.12 * flat), 53 * belly * (1 - 0.35 * flat), 50 * belly)
    return blend(back, egg(points, (0, -21 * belly + 10 * flat, 80), radii), 35)


def top(points, cheeks=0.0):
    shape = blend(egg(points, (0, 0, 130), (43, 39, 40)), sausage(points, (0, 2, 152), (0, 3, 190), 25, 5.5), 32)
    if cheeks > 0.0:
        for side in (1, -1):
            puffed = egg(points, (24 * side, -24, 123), (17 * cheeks, 14 * cheeks, 13 * cheeks))
            shape = blend(shape, puffed, 10)
    # The pleats, deepest just under the cord.
    height = points[..., 2]
    around = np.arctan2(points[..., 0], points[..., 1] - 2)
    deep = 2.6 * smooth(height, 154, 176) * (1 - 0.75 * smooth(height, 180, 192))
    shape = shape + deep * np.cos(9 * around + 0.07 * (height - 150))
    return blend(shape, egg(points, (0, 3, 195.5), (10.5, 10.5, 8)), 5)


def dough(points, belly=1.0, flat=0.0, cheeks=0.0):
    return blend(torso(points, belly, flat), top(points, cheeks), 30)


def arm(points):
    return blend(sausage(points, SHOULDER, ELBOW, 16.0, 13.5), sausage(points, ELBOW, HAND, 13.5, 12.8), 8)


def leg(points):
    leg_ = sausage(points, HIP, ANKLE, 21, 15.5)
    # The feet point a little outward.
    turn = np.radians(14)
    offset = points - vec(29, -5, 10.5)
    turned = np.stack(
        [
            offset[..., 0] * np.cos(turn) + offset[..., 1] * np.sin(turn),
            -offset[..., 0] * np.sin(turn) + offset[..., 1] * np.cos(turn),
            offset[..., 2],
        ],
        -1,
    )
    return blend(leg_, egg(turned, (0, 0, 0), (16.5, 23.5, 10.5)), 12)


def on_face(aside, height, off=0.0, cheeks=0.0):
    """Points on the front of the face. `off` is how far in front of it."""
    aside, height = np.broadcast_arrays(np.atleast_1d(aside).astype(float), np.atleast_1d(height).astype(float))
    start = np.stack([aside, np.full(aside.shape, -130.0), height], -1)
    hit = cast(lambda points: dough(points, cheeks=cheeks), start, vec(0, 1, 0))
    return hit - vec(0, off, 0)


# --- Putting it together --------------------------------------------------------------


class Model:
    def __init__(self):
        self.bones = {}  # name: (parent, where it starts, where it points)
        self.parts = []

    def bone(self, name, parent, start, way):
        self.bones[name] = (parent, np.asarray(start, float), np.asarray(start, float) + np.asarray(way, float))

    def add(self, mesh, color, weights, player=0.0, rough=0.5, normals=None, shapes=None, dough=False):
        points, faces = mesh
        count = len(points)
        if isinstance(weights, str):
            weights = {weights: np.ones(count)}
        self.parts.append(
            dict(
                points=points,
                faces=faces,
                normals=normals,
                color=np.broadcast_to(color, (count, 3)),
                player=np.broadcast_to(player, count).astype(float),
                rough=np.full(count, rough),
                dough=np.full(count, float(dough)),
                weights={bone: np.broadcast_to(share, count) for bone, share in weights.items()},
                shapes=shapes or {},
            )
        )


def body_weights(points):
    """How much each bone of the body moves each point."""
    aside, depth, height = points.T
    tip = smooth(height, 152, 186)
    head = smooth(height, 78, 108) * (1 - tip)
    rest = 1 - tip - head
    pelvis = rest * (1 - smooth(height, 46, 72))
    rest = rest - pelvis
    belly = 0.85 * rest * smooth(-depth, 8, 45)
    return {"pelvis": pelvis, "spine": rest - belly, "belly": belly, "head": head, "tip": tip}


def belly_shapes(points):
    """How far each point goes when the belly swells or gets pressed flat. Everything that lies on
    the dough goes along, also the mouth, so nothing sinks in or comes loose."""
    aside, depth, height = points.T
    here = smooth(height, 18, 62) * (1 - smooth(height, 66, 144))
    out = (points - vec(0, 4, 74)) * vec(1, 1, 0.45)
    out /= np.linalg.norm(out, axis=1, keepdims=True)
    swell = 16.0 * here * (0.45 + 0.55 * smooth(-depth, -30, 35))
    flat = here * smooth(-depth, -20, 40)
    pressed = np.stack([0.14 * flat * aside, -0.30 * flat * np.minimum(depth, 0), 0.10 * flat * (height - 80)], -1)
    return {"belly_bulge": swell[:, None] * out, "belly_squash": pressed}


def puffed(points):
    """The same for full cheeks."""
    rest = onto(dough, points)
    face = smooth(points[:, 2], 100, 112)[:, None]
    return {"cheeks": face * (onto(lambda p: dough(p, cheeks=1.0), rest, 14) - rest)}


def add_body(model, thin):
    model.bone("root", None, (0, 0, 0), (0, 0, 15))
    model.bone("pelvis", "root", (0, 0, 45), (0, 0, 21))
    model.bone("spine", "pelvis", (0, 0, 66), (0, 0, 28))
    model.bone("belly", "spine", (0, -12, 80), (0, -35, 0))
    model.bone("head", "spine", (0, 0, NECK), (0, 0, 55))
    model.bone("tip", "head", (0, 2, 158), (0, 0, 38))

    points, faces = thin(*skin(dough, (-66, -80, 18), (66, 62, 208), 2.0), 9000)
    points = onto(dough, points, 2)
    color = DOUGH + (WARM - DOUGH) * (0.5 * smooth(points[:, 2], 162, 195))[:, None]
    model.add(
        (points, faces), color, body_weights(points), rough=0.5, normals=slope(dough, points),
        shapes={**belly_shapes(points), **puffed(points)},
        dough=True,
    )

    for side, name in ((1, "l"), (-1, "r")):
        flip = vec(side, 1, 1)
        model.bone(f"upperarm_{name}", "spine", SHOULDER * flip, (ELBOW - SHOULDER) * flip)
        model.bone(f"lowerarm_{name}", f"upperarm_{name}", ELBOW * flip, (HAND - ELBOW) * flip)
        points, faces = thin(*skin(arm, (20, -30, 66), (100, 20, 132), 2.0), 1400)
        along = (points - SHOULDER) @ (HAND - SHOULDER) / np.linalg.norm(HAND - SHOULDER)
        middle = (ELBOW - SHOULDER) @ (HAND - SHOULDER) / np.linalg.norm(HAND - SHOULDER)
        lower = smooth(along, middle - 9, middle + 9)
        weights = {f"upperarm_{name}": 1 - lower, f"lowerarm_{name}": lower}
        model.add((points * flip, faces[:, ::side]), DOUGH, weights, normals=slope(arm, points) * flip, dough=True)

        model.bone(f"thigh_{name}", "pelvis", HIP * flip, (ANKLE - HIP) * flip)
        model.bone(f"foot_{name}", f"thigh_{name}", ANKLE * flip, vec(4, -18, -8) * flip)
        points, faces = thin(*skin(leg, (0, -36, -2), (56, 28, 72), 2.0), 1600)
        foot = 1 - smooth(points[:, 2], 12, 30)
        weights = {f"thigh_{name}": 1 - foot, f"foot_{name}": foot}
        color = DOUGH + (WARM - DOUGH) * (0.6 * (1 - smooth(points[:, 2], 0, 25)))[:, None]
        model.add((points * flip, faces[:, ::side]), color, weights, normals=slope(leg, points) * flip, dough=True)

    for side in (1, -1):
        # The blush lies on the skin and fades into it.
        rings, around = 7, 24
        far = np.repeat(np.linspace(0.02, 1.0, rings), around)
        turns = np.tile(np.linspace(0, 2 * np.pi, around, endpoint=False), rings)
        spot = 28.0 * side + 11.5 * far * np.cos(turns), 129.5 + 8.5 * far * np.sin(turns)
        points = on_face(*spot, 0.12)
        color = DOUGH + (BLUSH - DOUGH) * (0.8 * (1 - smooth(far, 0.3, 1.0)))[:, None]
        faces = facing_front(points, sheet(rings, around, True))
        model.add((points, faces), color, "head", normals=slope(dough, points), 
            shapes={**belly_shapes(points), "cheeks": on_face(*spot, 0.6, 1.0) - points}, dough=True)


def add_belt(model):
    # Three folds of cloth around the hips, a little lower in front.
    around, folds, steps = 72, 3, 24
    turns = np.linspace(0, 2 * np.pi, around, endpoint=False)
    out = np.stack([np.sin(turns), -np.cos(turns), 0 * turns], -1)
    rows = []
    across = np.linspace(0, 1, steps + 1)
    thick = 5.2 * (0.72 + 0.28 * np.abs(np.sin(across * np.pi * folds)) ** 0.5)
    thick *= np.minimum(1, 9 * np.minimum(across, 1 - across) + 0.15) ** 0.5
    for share, off in [(0, -5.0), *zip(across, thick), (1, -5.0)]:
        start = 130 * out
        start[:, 2] = 42 + 26.5 * share - 5 * np.cos(turns)
        rows.append(cast(torso, start, -out) + off * out)
    points = np.concatenate(rows)
    faces = outward(points - vec(0, 0, 55), sheet(len(rows), around, True))
    model.add((points, faces), 0.0, body_weights(points), player=1.0, rough=0.8, shapes=belly_shapes(points))

    # A soft bow with two tails that swing.
    knot = rows[len(rows) // 2][5]
    out_there = knot - vec(0, 0, knot[2])
    way = out_there / np.linalg.norm(out_there)
    aside = vec(-way[1], way[0], 0)
    here = {bone: share[0] for bone, share in body_weights(knot[None]).items()}
    moves = belly_shapes(knot[None])

    def bow(mesh, player, tail=None, loose=0.0):
        count = len(mesh[0])
        weights = {name: share * (1 - loose) * np.ones(count) for name, share in here.items()}
        if tail:
            weights[tail] = loose
        shapes = {name: np.repeat(move, count, 0) for name, move in moves.items()}
        model.add(mesh, 0.0, weights, player, 0.8, shapes=shapes)

    turn = lambda tilt: np.stack([aside * np.cos(tilt) + vec(0, 0, np.sin(tilt)), way, vec(0, 0, np.cos(tilt)) - aside * np.sin(tilt)], -1)
    for side, name in ((1, "l"), (-1, "r")):
        bow(ball(knot + 11.5 * side * aside + 3 * way + vec(0, 0, 3), (11.5, 6, 7.5), 20, turn(0.38 * side)), 1.0)
        model.bone(f"tail_{name}", "pelvis", knot + 3 * way, 6 * side * aside - vec(0, 0, 20))
        share = np.linspace(0, 1, 10)[:, None]
        path = knot + (3 - 1.5 * share) * way + side * (3 + 7.5 * share) * aside - vec(0, 0, 1) * (2 + 20 * share)
        tail = tube(path, 3.2 + 1.6 * share[:, 0], 12)
        # The top stays with the knot, wherever the belly takes it. The rest swings.
        bow(tail, 0.9, f"tail_{name}", smooth(knot[2] - tail[0][:, 2], 2, 13))
    bow(ball(knot + 5.5 * way, (5.5, 5.5, 6), 18), 0.75)

    # The cord around the top.
    turns = np.linspace(0, 2 * np.pi, 32, endpoint=False)
    for height, radius in ((187.0, 9.6), (182.4, 12.0)):
        path = np.stack([radius * np.cos(turns), 3 + radius * np.sin(turns), np.full(32, height)], -1)
        points, faces = tube(path, 3.1, 8, closed=True)
        model.add((points, faces), 0.0, "tip", player=1.0, rough=0.8)


def facing_front(points, faces):
    a, b, c = (points[faces[:, i]] for i in range(3))
    return faces if np.cross(b - a, c - a)[:, 1].sum() < 0 else faces[:, ::-1]


def add_eyes(model):
    front = np.stack([vec(1, 0, 0), vec(0, 0, 1), vec(0, -1, 0)], -1)
    for side, name in ((1, "l"), (-1, "r")):
        middle = on_face(EYE_ASIDE * side, EYE_HEIGHT)[0] + vec(0, 0.42 * EYE, 0)
        ahead = vec(0, -10, 0)
        # The ball and everything on it turn around its middle.
        model.bone(f"eye_{name}", "head", middle, ahead)
        for part in ("gaze", "lidup", "liddown"):
            model.bone(f"{part}_{name}", f"eye_{name}", middle, ahead)
        model.add(ball(middle, EYE, 28), WHITE, f"eye_{name}", rough=0.12)

        deep = np.sqrt(EYE**2 - PUPIL**2)
        spot = middle - vec(0, EYE, 0)

        def dot(mesh, color, rough):
            shrink = (mesh[0] - spot) * vec(-0.5, 0, -0.5)
            model.add(mesh, color, f"gaze_{name}", rough=rough, shapes={"small_pupils": shrink})

        dot(ball(middle - vec(0, deep, 0), (PUPIL, PUPIL, EYE - deep + 0.5), 24, front), BLACK, 0.1)
        for x, z, size in ((-0.42, 0.45, 0.30), (0.38, -0.35, 0.14)):
            x, z, size = x * PUPIL, z * PUPIL, size * PUPIL
            y = np.sqrt(EYE**2 - x * x - z * z) + 0.7
            dot(ball(middle + vec(x, -y, z), (size, size, 0.4), 12, front), vec(1, 1, 1), 0.1)
        # Built half shut: the edges meet across the middle of the eye.
        model.add(shell(middle, 1.07 * EYE, True), WARM, f"lidup_{name}", dough=True)
        model.add(shell(middle, 1.07 * EYE, False), WARM, f"liddown_{name}", dough=True)

    # Two more pairs of eyes, drawn as lines: happy arcs, and squeezed shut.
    across = np.linspace(-1, 1, 14)
    middle = on_face(0, EYE_HEIGHT)[0]
    for name in ("happy", "ouch"):
        model.bone(name, "head", middle, (0, -10, 0))
    for side in (1, -1):
        arc = on_face(EYE_ASIDE * side + 9.4 * across, EYE_HEIGHT - 2 + 7.3 * (1 - across**2), 0.6)
        model.add(tube(arc, 1.75 * (1 - 0.35 * np.abs(across) ** 3)), INK, "happy", rough=0.45)
        bend = np.abs(across)
        squeeze = on_face(EYE_ASIDE * side + side * (9 * bend - 4), EYE_HEIGHT + 7.0 * across, 0.6)
        model.add(tube(squeeze, 1.75 * (1 - 0.3 * bend**3)), INK, "ouch", rough=0.45)


def add_mouth(model, name, wide, up=0.0, down=0.0, corners=0.0, lean=0.0, teeth=0, top_teeth=0.0, tongue="", wave=0.0, cheeks=0.0):
    """Every mouth is always there, on a bone of its own. The game shrinks the ones it doesn't
    need to nothing."""
    bone = f"mouth_{name}"
    # On full cheeks it sits a little further out, because they are not always all the way full.
    face = lambda aside, height, off: on_face(aside, height, off + 0.9 * cheeks, cheeks)
    model.bone(bone, "head", face(0, MOUTH_HEIGHT, 0)[0], (0, -10, 0))
    put = lambda mesh, color, where=bone, rough=0.5: model.add(mesh, color, where, rough=rough, shapes=belly_shapes(mesh[0]))
    middle = lambda t: MOUTH_HEIGHT + corners * t * t + lean * t + wave * np.sin(11 * t)
    if up + down == 0:
        t = np.linspace(-1, 1, 20)
        put(tube(face(wide * t, middle(t), 0.1), 1.35 * (1 - 0.3 * t**4)), INK, rough=0.45)
        return
    round_ = lambda t: np.sqrt(np.maximum(1 - np.abs(t) ** 2.6, 0))
    high, low = (lambda t: middle(t) + up * round_(t)), (lambda t: middle(t) - down * round_(t))

    t = np.sin(np.linspace(-0.5 * np.pi, 0.5 * np.pi, 30))
    outline = np.concatenate([np.stack([wide * t, high(t)], -1), np.stack([wide * t, low(t)], -1)[-2:0:-1]])
    center = np.array([0.0, MOUTH_HEIGHT + 0.5 * (up - down)])
    # A dark edge all around, or white teeth would get lost in the pale dough.
    away = outline - center
    edge = outline + 1.1 * away / np.linalg.norm(away, axis=1, keepdims=True)
    rings = [center + (edge - center) * share for share in np.linspace(0.02, 1, 8)]
    flat = np.concatenate(rings)
    points = face(flat[:, 0], flat[:, 1], 0.4)
    put((points, facing_front(points, sheet(len(rings), len(outline), True))), MOUTH, rough=0.6)
    lip = tube(face(*(edge + 0.6 * away / np.linalg.norm(away, axis=1, keepdims=True)).T, 0.1), 1.3, 8, closed=True)
    put(lip, 0.5 * (DOUGH + WARM))

    def patch(first, last, bottom, upper, thick, color, rough, rows=8, columns=5):
        t = np.repeat(np.linspace(first, last, rows), columns)
        share = np.tile(np.linspace(0, 1, columns), rows)
        rounded = (1 - np.abs(np.repeat(np.linspace(-1, 1, rows), columns)) ** 6) * (1 - np.abs(2 * share - 1) ** 6)
        height = bottom(t) + (np.maximum(upper(t), bottom(t) + 0.05) - bottom(t)) * share
        points = face(wide * t, height, 0.5) - vec(0, 1, 0) * (thick * rounded)[:, None]
        put((points, facing_front(points, sheet(rows, columns))), color, rough=rough)

    if teeth:
        edges = np.linspace(-0.96, 0.96, teeth + 1)
        half = lambda t: 0.5 * (high(t) + low(t))
        for first, last in zip(edges[:-1] + 0.012, edges[1:] - 0.012):
            patch(first, last, lambda t: half(t) + 0.3, high, 0.8, TOOTH, 0.25)
            patch(first, last, low, lambda t: half(t) - 0.3, 0.8, TOOTH, 0.25)
    if tongue == "in":
        hill = lambda t: low(t) + 0.42 * down * np.sqrt(np.maximum(1 - (t / 0.62) ** 2, 0))
        patch(-0.62, 0.62, low, hill, 1.3, TONGUE, 0.38, 18, 6)
    if top_teeth:
        patch(-0.9, 0.9, lambda t: high(t) - top_teeth * round_(t), high, 0.8, TOOTH, 0.25, 24)
    if tongue == "out":
        model.bone("tongue", bone, face(0, MOUTH_HEIGHT, 0)[0], (3, -8, -8))
        knots = vec(0, 3, 0, 1, -3, -2, 3, -8, -5, 6, -13, -10, 10, -16, -18, 13, -15, -25).reshape(6, 3)
        share = np.linspace(0, 1, 18)
        path = np.stack([np.interp(share, np.linspace(0, 1, 6), knots[:, axis]) for axis in range(3)], -1)
        for _ in range(4):
            path[1:-1] = 0.25 * path[:-2] + 0.5 * path[1:-1] + 0.25 * path[2:]
        tongue_out = tube(face(0, MOUTH_HEIGHT, 0)[0] + path, 4.6 + 1.6 * np.sin(2.6 * share), 12)
        put(tongue_out, TONGUE, "tongue", rough=0.38)


def build(thin):
    """The whole model. `thin(points, faces, count)` brings a mesh down to about that many triangles."""
    model = Model()
    add_body(model, thin)
    add_belt(model)
    add_eyes(model)
    for name, mouth in MOUTHS.items():
        add_mouth(model, name, **mouth)
    return model
