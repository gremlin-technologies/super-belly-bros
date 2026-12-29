"""The heads: what each one looks like, its hair, and the faces all of them can make.

A head is a model of its own that brings its neck along. Its numbers count from where it stands
on the neck. The faces are the same for all, but everything in them sits where the head has room.
"""
import numpy as np

from wrestler.model import GOLD, HEAD, INK, NECK, Model, plaster
from shared.shapes import (
    ball, blend, box, cast, egg, linear, onto, overlap, sausage, sheet, shell, skin, slope, smooth, strand, tube, vec,
)

MOUTH = linear("#4b0f1c")
TOOTH = vec(0.92, 0.90, 0.84)
TONGUE = linear("#f0657a")
WHITE = vec(0.93, 0.93, 0.92)
BLACK = vec(0.012, 0.010, 0.014)
BRUISE = linear("#6f4bb8")

# Every mouth: half its width, how far it opens up and down, how much the corners go up, how
# much it leans to one side, and what's in it. "calm" is the one a head has when nothing happens,
# and most heads bring their own.
MOUTHS = {
    "calm": dict(wide=7.5, corners=2.4),
    "smug": dict(wide=8.0, corners=2.0, lean=2.4),
    "pressed": dict(wide=5.5, corners=-1.6),
    "grit": dict(wide=11.5, up=4.6, down=5.0, corners=-2.0, teeth=6, cheeks=1.0),
    "worry": dict(wide=13.0, up=2.8, down=5.6, corners=-3.4, teeth=8, wave=0.8),
    "shock": dict(wide=7.6, up=6.0, down=7.6, lean=1.6, tongue="out"),
    "laugh": dict(wide=13.0, up=1.4, down=10.4, corners=3.6, top_teeth=3.8, tongue="in"),
    "mad": dict(wide=15.0, up=2.2, down=7.6, corners=5.0, teeth=8),
}


# --- The heads ------------------------------------------------------------------------


def tapered(points, low, high, first, last):
    """Wider or narrower with the height."""
    size = first + (last - first) * smooth(points[..., 2], low, high)
    return np.concatenate([points[..., :2] / size[..., None], points[..., 2:]], -1)


def block(p):
    return box(tapered(p, 0, 60, 1.02, 0.94), (0, 0, 31), (20.5, 20.5, 31), 10.5)


def anvil(p):
    return box(tapered(p, 6, 42, 1.30, 0.92), (0, 0, 29), (20, 20, 29), 9.5)


def bulb(p):
    return blend(egg(p, (0, 1, 38), (27.5, 25, 23.5)), box(p, (0, -2, 15), (15, 15, 15), 9), 16)


def loaf(p):
    return box(tapered(p, 0, 45, 1.06, 0.95), (0, 0, 23.5), (28.5, 21.5, 23.5), 13.5)


def pear(p):
    return blend(egg(p, (0, 0, 19), (28, 24, 19)), egg(p, (0, 1, 41), (19, 18, 19)), 18)


def bean(p):
    return box(tapered(p, 0, 66, 1.05, 0.98), (0, 0, 34), (19.5, 19.5, 34), 17)


def wedge(p):
    return box(tapered(p, 2, 50, 0.74, 1.22), (0, 0, 27), (21, 19, 27), 9)


def pebble(p):
    return blend(egg(p, (0, 0, 29), (25, 22, 29)), egg(p, (0, -3, 10), (13, 12, 9)), 8)


HEADS = {
    # shape: the head without its nose. ears: aside, back, up, size. eyes: aside, up, size.
    # brow: up, tilt, thickness. nose: the ball at its end, and the bridge that leads there.
    "Block": dict(
        shape=block, ears=(21.5, 2, 33, 5.5), eyes=(9.8, 37.5, 8.2), brow=(0, 14, 2.3), mouth=12.5, size=0.95, room=15, lump_l=(0.9, -0.4, 0.42),
        nose=dict(tip=(0, -27, 24.5), size=(8.2, 7, 5.2), bridge=(0, -19, 40)), hair="swoop",
        calm=dict(wide=10.0, up=3.4, down=3.8, corners=-1.6, teeth=6),
    ),
    "Anvil": dict(
        shape=anvil, ears=(20, 3, 38, 5), eyes=(9.8, 38.5, 8.8), brow=(2, -6, 1.9), mouth=13, size=1.1, room=17,
        nose=dict(tip=(0, -27, 28.5), size=(6, 7.5, 5.5), bridge=(0, -18, 42)), hair="spikes",
        calm=dict(wide=8.0, up=2.6, down=3.0, teeth=5, lean=1.6),
    ),
    "Bulb": dict(
        shape=bulb, ears=(25.5, 3, 31, 5.5), eyes=(10.8, 36.5, 9.2), brow=(1, -12, 1.8), mouth=11.5, size=0.85, room=12.5,
        nose=dict(tip=(0, -27, 27), size=(8.8, 8.5, 8)), hair="curls",
        calm=dict(wide=11.0, up=0.6, down=6.4, corners=3.4, top_teeth=2.8),
    ),
    "Loaf": dict(
        shape=loaf, ears=(30, 3, 24, 10), eyes=(11.5, 29.5, 9.5), brow=(0, 4, 2.6), mouth=9.5, size=1.0, room=17,
        nose=dict(tip=(0, -37, 22), size=(6.2, 6.5, 5.6), bridge=(0, -19, 27)), hair="sprig",
        calm=dict(wide=11.0, corners=2.8, lean=2.8),
    ),
    "Pear": dict(
        shape=pear, ears=(20, 2, 34, 4.6), eyes=(9.6, 37.5, 8.8), brow=(1, -8, 1.6), mouth=13, size=1.1, room=17,
        nose=dict(tip=(0, -24, 28), size=(5.2, 5, 4.6)), hair="puffs",
        calm=dict(wide=6.5, up=0.4, down=3.4, corners=1.6, top_teeth=2.4),
    ),
    "Bean": dict(
        shape=bean, ears=(20, 2, 34, 4.6), eyes=(9.4, 39.5, 8.6), brow=(4, -3, 1.6), mouth=13, size=0.95, room=14,
        nose=dict(tip=(0, -25, 26.5), size=(4.4, 7.5, 10)), hair="bowl",
        calm=dict(wide=7.0, corners=-1.0, lean=-1.8),
    ),
    "Wedge": dict(
        shape=wedge, ears=(24.5, 2, 33, 6.5), eyes=(11.5, 34, 9.8), brow=(0, -14, 1.7), mouth=10.5, size=0.8, room=11.5,
        nose=dict(tip=(0, -23, 25), size=(5.5, 6.5, 4.2)), hair="palm",
        calm=dict(wide=9.0, up=0.6, down=4.4, corners=2.8, top_teeth=2.6, lean=1.0),
    ),
    "Pebble": dict(
        shape=pebble, ears=(24, 2, 28, 5), eyes=(10.4, 33.5, 9.4), brow=(1, 2, 1.7), mouth=10.5, size=0.85, room=12,
        nose=dict(tip=(0, -26, 23), size=(7, 7.5, 6)), hair="waves",
        calm=dict(wide=5.0, up=2.6, down=3.0),
    ),
}


# --- Hair -----------------------------------------------------------------------------


def cap(shape, p, thick, line):
    """Hair close to the skin, above a line."""
    return overlap(shape(p) - thick, line - p[..., 2], 3)


def swoop(shape, p):
    result = cap(shape, p, 2.2, 54.5 + 0.16 * p[..., 1])
    for x, y, up in ((-13, 3, 4), (-5, -3, 7), (4, -6, 8.5)):
        lock = [(x - 5, 14, 60), (x, y, 66 + up), (x + 9, y - 14, 65 + up), (x + 17, y - 20, 60 + 0.7 * up), (x + 21.5, y - 19, 62 + up)]
        result = blend(result, strand(p, lock, [7, 8.5, 7.5, 4.5, 1.2]), 3.5)
    return result


def spikes(shape, p):
    result = cap(shape, p, 2.2, 52.5 + 0.10 * p[..., 1])
    for i, x in enumerate((-15, -5, 5, 15)):
        for j, y in enumerate((-13, 2, 15)):
            end = (1.35 * x + 3 * (j - 1), y - 9 + 2 * i, 74 + 5 * ((i + j) % 2))
            result = blend(result, strand(p, [(0.9 * x, y, 54), end], [7.4, 1.3]), 2.5)
    return result


def curls(shape, p):
    result = cap(shape, p, 1.5, 46 - 0.35 * p[..., 1])
    sizes = np.random.RandomState(4).rand(44)
    for i, size in enumerate(sizes):
        up = 1 - i / 43 * 0.95
        turn, out = 2.399 * i, np.sqrt(max(1 - up * up, 0))
        middle = vec(28.5 * out * np.cos(turn), 3 + 26 * out * np.sin(turn), 39 + 24.5 * up)
        if middle[1] < -8 and middle[2] < 57:
            continue
        result = blend(result, np.linalg.norm(p - middle, axis=-1) - (7.6 + 2.0 * size), 1.6)
    return result


def sprig(shape, p):
    share = np.linspace(0, 1, 15)
    turn, wide = 9.5 * share, 8.5 * (1 - 0.55 * share)
    knots = np.stack([wide * np.sin(turn) * share**0.5, 2 - 2 * np.cos(turn) * share, 45 + 27 * share + 3.5 * np.cos(turn) * share], -1)
    return strand(p, list(knots), list(3.2 * (1 - 0.45 * share)), 1)


def puffs(shape, p):
    result = cap(shape, p, 2.0, 57 + 0.30 * np.minimum(p[..., 1], 0) - 0.55 * np.maximum(p[..., 1], 0))
    for side in (1, -1):
        middle = vec(21 * side, 4, 60)
        for i in range(26):
            up = 1 - 2 * (i + 0.5) / 26
            turn = 2.399 * i + side
            out = np.sqrt(1 - up * up)
            spot = middle + 9.6 * vec(out * np.cos(turn), out * np.sin(turn), up)
            result = np.minimum(result, blend(np.linalg.norm(p - middle, axis=-1) - 10, np.linalg.norm(p - spot, axis=-1) - 4.6, 1.5))
    return result


def bowl(shape, p):
    whole = cap(shape, p, 4.6, 20 + 0.1 * p[..., 1])
    opening = box(p, (0, -34, 16), (17.5, 30, 35.5), 7)
    return overlap(whole + 0.35 * np.cos(1.1 * p[..., 0]) * np.cos(1.1 * p[..., 1]), -opening, 2.5)


def palm(shape, p):
    result = cap(shape, p, 1.6, 53 + 0.16 * p[..., 1])
    result = blend(result, sausage(p, (0, 2, 52), (0, 2, 66), 9, 5), 4)
    for i in range(9):
        turn = 2 * np.pi * i / 9 + 0.2
        way = vec(np.cos(turn), np.sin(turn), 0)
        long = 1 + 0.18 * np.cos(3.7 * i)
        lock = [vec(0, 2, 64), vec(0, 2, 74) + 5 * way, vec(0, 2, 80) + 15 * long * way, vec(0, 2, 73) + 24 * long * way, vec(0, 2, 63) + 27 * long * way]
        result = blend(result, strand(p, lock, [4.5, 4.8, 4.8, 3.6, 0.9]), 1.6)
    return result


def waves(shape, p):
    # Parted in the middle, down to the chin.
    side = np.abs(p[..., 0])
    whole = cap(shape, p, 4.8 + 1.5 * np.sin(0.42 * p[..., 2] + 0.1 * side) * smooth(side, 8, 18), 7 + 0.12 * p[..., 1])
    wide = 20.0 * np.sqrt(np.clip((56 - p[..., 2]) / 24, 0, 1)) + 0.6
    opening = np.maximum(side - wide, p[..., 1] + 4)
    return overlap(whole, -opening, 2.5)


HAIR = dict(swoop=swoop, spikes=spikes, curls=curls, sprig=sprig, puffs=puffs, bowl=bowl, palm=palm, waves=waves)


# --- Putting a head together ----------------------------------------------------------


def outward_star(points, faces):
    """Its triangles face out, and each has its own corners, so the edges stay sharp."""
    middle = points.mean(0)
    a, b, c = (points[faces[:, i]] for i in range(3))
    inside = (np.cross(b - a, c - a) * ((a + b + c) / 3 - middle)).sum(1) < 0
    faces = np.where(inside[:, None], faces[:, ::-1], faces)
    return points[faces].reshape(-1, 3), np.arange(3 * len(faces)).reshape(-1, 3)


def facing_front(points, faces):
    """Turns a sheet on the face to the front. Returns its triangles and which way each point faces."""
    a, b, c = (points[faces[:, i]] for i in range(3))
    ways = np.cross(b - a, c - a)
    if ways[:, 1].sum() > 0:
        faces, ways = faces[:, ::-1], -ways
    normals = np.zeros_like(points)
    for corner in range(3):
        np.add.at(normals, faces[:, corner], ways)
    return faces, normals / np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-9)


class Head:
    def __init__(self, look, thin):
        self.look, self.thin = look, thin
        self.model = Model()
        self.model.bone("head", "spine", NECK, (0, 0, 40))

    def face(self, points, cheeks=0.0):
        """The head without nose, ears and neck."""
        p = points - vec(0, 0, HEAD)
        result = self.look["shape"](p)
        if cheeks:
            for side in (1, -1):
                puffed = egg(p, (15 * side, -12, self.look["mouth"] + 2), (10.5, 11, 9))
                result = result + (np.minimum(blend(result, puffed, 6), result) - result) * cheeks
        return result

    def whole(self, points, cheeks=0.0):
        p = points - vec(0, 0, HEAD)
        nose = self.look["nose"]
        result = self.face(points, cheeks)
        end = egg(p, nose["tip"], nose["size"])
        if "bridge" in nose:
            end = blend(end, sausage(p, nose["bridge"], nose["tip"], 3.6, 0.8 * min(nose["size"])), 4)
        result = blend(result, end, 3.5)
        aside, back, up, size = self.look["ears"]
        mirrored = np.concatenate([np.abs(p[..., :1]), p[..., 1:]], -1)
        ear = egg(mirrored, (aside, back, up), (0.6 * size, 0.8 * size, size))
        dent = egg(mirrored, (aside + 0.6 * size, back - 0.35 * size, up), (0.42 * size, 0.6 * size, 0.62 * size))
        result = blend(result, overlap(ear, -dent, 1.5), 2)
        return blend(result, sausage(points, (0, 5, 116), (0, 2, HEAD + 6), 9.6, 8.5), 5)

    def on_face(self, aside, up, off=0.0, cheeks=0.0):
        """Points on the front of the face. `off` is how far in front of it."""
        aside, up = np.broadcast_arrays(np.atleast_1d(aside).astype(float), np.atleast_1d(up).astype(float))
        start = np.stack([aside, np.full(aside.shape, -90.0), HEAD + up], -1)
        shape = lambda points: self.face(points, cheeks)
        hit = cast(shape, start, vec(0, 1, 0))
        # Past the edge of the face there's nothing to hit. Those stay level with the last that did.
        good = (np.abs(shape(hit)) < 0.6) & (hit[:, 1] < 0)
        if not good.all():
            near = np.linalg.norm(start[:, None] - start[good][None], axis=-1).argmin(1)
            hit[:, 1] = hit[good][near][:, 1]
        return hit - vec(0, off, 0)

    def build(self):
        self.add_skin()
        self.add_hair()
        self.add_eyes()
        for name, mouth in MOUTHS.items():
            self.add_mouth(name, **(self.look["calm"] if name == "calm" else self.sized(mouth)))
        self.add_damage()
        return self.model

    def sized(self, mouth):
        size, room = self.look["size"], self.look["mouth"]
        scaled = {key: value * size if key in ("wide", "up", "down", "corners", "lean", "top_teeth", "wave") else value for key, value in mouth.items()}
        scaled["wide"] = min(scaled["wide"], self.look["room"])
        if "down" in scaled:
            scaled["down"] = min(scaled["down"], room - 2.2 + min(0, scaled.get("corners", 0)))
        return scaled

    def add_skin(self):
        points, faces = self.thin(*skin(self.whole, (-46, -50, 112), (46, 34, 212), 1.3), 7000)
        points = onto(self.whole, points, 2)
        p = points - vec(0, 0, HEAD)
        nose = self.look["nose"]
        blush = 0.7 * smooth(-egg(p, nose["tip"], nose["size"]), -2, 1.2)
        aside, up, size = self.look["eyes"]
        far = np.sqrt(((np.abs(p[:, 0]) - aside - 5) / 7) ** 2 + ((p[:, 2] - self.look["mouth"] - 9) / 5) ** 2)
        blush = np.maximum(blush, 0.6 * (1 - smooth(far, 0.3, 1.3)) * (p[:, 1] < -5))
        head = smooth(points[:, 2], 122, 138)
        self.model.add(
            (points, faces), 0.0, {"spine": 1 - head, "head": head}, skin=1.0, blush=blush, rough=0.5,
            normals=slope(self.whole, points),
            shapes={"cheeks": onto(lambda q: self.whole(q, 1.0), points, 14) - points},
        )

    def add_hair(self):
        shape = lambda points: HAIR[self.look["hair"]](self.look["shape"], points - vec(0, 0, HEAD))
        points, faces = self.thin(*skin(shape, (-44, -42, 142), (44, 42, 230), 1.3), 7000)
        # The further from the head, the more it swings.
        self.model.bone("hair", "head", vec(0, 2, HEAD + 48), (0, 0, 20))
        loose = 0.95 * smooth(self.face(points), 3, 16)
        shade = 0.85 + 0.35 * smooth(points[:, 2], HEAD + 35, HEAD + 75)
        # Hair that took a few hits stands out in waves.
        around = np.arctan2(points[:, 0], points[:, 1] - 2)
        out = (points - vec(0, 2, HEAD + 34)) * vec(1, 1, 0.8)
        out /= np.linalg.norm(out, axis=1, keepdims=True)
        wild = np.sin(5 * around + 0.21 * points[:, 2]) + 0.6 * np.sin(3 * around - 0.33 * points[:, 2] + 1)
        self.model.add(
            (points, faces), 0.0, {"head": 1 - loose, "hair": loose}, hair=shade, rough=0.42, normals=slope(shape, points),
            shapes={"messy": out * (4.5 * loose * (0.7 + wild))[:, None]},
        )
        if self.look["hair"] == "palm":
            turns = np.linspace(0, 2 * np.pi, 24, endpoint=False)
            ring = np.stack([6.2 * np.cos(turns), 2 + 6.2 * np.sin(turns), np.full(24, HEAD + 64.0)], -1)
            self.model.add(tube(ring, 2.3, 8, closed=True), 0.0, {"head": 0.3 * np.ones(192 + 8), "hair": 0.7 * np.ones(192 + 8)}, player=1.0, rough=0.7)

    def add_eyes(self):
        model = self.model
        aside, up, size = self.look["eyes"]
        pupil = 0.52 * size
        front = np.stack([vec(1, 0, 0), vec(0, 0, 1), vec(0, -1, 0)], -1)
        brow_up, tilt, thick = self.look["brow"]
        for side, name in ((1, "l"), (-1, "r")):
            middle = self.on_face(aside * side, up)[0] + vec(0, 0.45 * size, 0)
            ahead = vec(0, -10, 0)
            # The ball and everything on it turn around its middle.
            model.bone(f"eye_{name}", "head", middle, ahead)
            for part in ("gaze", "lidup", "liddown"):
                model.bone(f"{part}_{name}", f"eye_{name}", middle, ahead)
            model.add(ball(middle, size, 28), WHITE, f"eye_{name}", rough=0.12)

            deep = np.sqrt(size**2 - pupil**2)
            spot = middle - vec(0, size, 0)

            def dot(mesh, color, rough):
                shrink = (mesh[0] - spot) * vec(-0.5, 0, -0.5)
                model.add(mesh, color, f"gaze_{name}", rough=rough, shapes={"small_pupils": shrink})

            dot(ball(middle - vec(0, deep, 0), (pupil, pupil, size - deep + 0.4), 24, front), BLACK, 0.1)
            for x, z, share in ((-0.42, 0.45, 0.30), (0.38, -0.35, 0.14)):
                x, z, share = x * pupil, z * pupil, share * pupil
                y = np.sqrt(size**2 - x * x - z * z) + 0.55
                dot(ball(middle + vec(x, -y, z), (share, share, 0.3), 12, front), vec(1, 1, 1), 0.1)
            # Built half shut: the edges meet across the middle of the eye.
            for lid, upper in (("lidup", True), ("liddown", False)):
                model.add(shell(middle, 1.07 * size, upper), 0.0, f"{lid}_{name}", skin=0.92, blush=0.12)

            across = np.linspace(-1, 1, 14)
            wide = 0.95 * size
            turn = np.radians(tilt) * side
            x = aside * side + wide * across * np.cos(turn)
            z = up + 1.05 * size + 4.5 + brow_up - 1.6 * across**2 + wide * across * np.sin(turn)
            line = self.on_face(x, z, 0.35 * thick + 0.6)
            model.bone(f"brow_{name}", "head", line.mean(0), ahead)
            model.add(tube(line, thick * (1 - 0.45 * np.abs(across) ** 2.5), 12), 0.0, f"brow_{name}", hair=1.0, rough=0.5)

        # Two more pairs of eyes, drawn as lines: happy arcs, and squeezed shut.
        across = np.linspace(-1, 1, 14)
        middle = self.on_face(0, up)[0]
        for name in ("happy", "ouch"):
            model.bone(name, "head", middle, (0, -10, 0))
        for side in (1, -1):
            arc = self.on_face(aside * side + 0.8 * size * across, up - 2 + 0.62 * size * (1 - across**2), 0.5)
            model.add(tube(arc, 1.35 * (1 - 0.35 * np.abs(across) ** 3)), INK, "happy", rough=0.45)
            bend = np.abs(across)
            squeeze = self.on_face(aside * side + side * size * (0.75 * bend - 0.33), up + 0.6 * size * across, 0.5)
            model.add(tube(squeeze, 1.35 * (1 - 0.3 * bend**3)), INK, "ouch", rough=0.45)

    def on_head(self, way):
        """Where a ray from outside meets the head, without the hair, and the way back out."""
        way = np.asarray(way, float) / np.linalg.norm(way)
        middle = vec(0, 0, HEAD + 32)
        return cast(self.face, (middle + 80 * way)[None], -way)[0], way

    def add_damage(self):
        """What hits do to a head. Each has a bone of its own, and the game shows it when it's time."""
        model = self.model

        # Locks that stand out from the crown, bent this way and that.
        crown = self.on_head((0, 0.1, 1))[0]
        model.bone("cowlick", "head", crown - vec(0, 0, 6), (0, 0, 20))
        for turn, lean, long in ((0.5, 0.75, 32), (2.2, 0.7, 17), (3.7, 0.9, 26), (5.2, 0.5, 15)):
            root, way = self.on_head((0.55 * np.cos(turn), 0.45 * np.sin(turn) + 0.1, 1.0))
            side = vec(np.cos(turn), np.sin(turn), 0)
            # Up out of the hair, and over in a hook.
            bend = np.linspace(0, 1, 14)[:, None]
            angle = 2.9 * bend**1.7
            step = long / 13 * (np.cos(angle) * vec(0, 0, 1) + (np.sin(angle) + 0.25 * lean) * side)
            path = root - 2 * way + np.cumsum(step, 0) * 1.15
            model.add(tube(path, 3.1 - 1.7 * bend[:, 0], 8), 0.0, "cowlick", hair=1.0, rough=0.45)

        # Lumps, high enough to come out of any hair, and red on top.
        hair = lambda points: HAIR[self.look["hair"]](self.look["shape"], points - vec(0, 0, HEAD))
        for name, way, wide in (("lump_l", (0.42, -0.30, 0.9), 11.0), ("lump_r", (-0.65, -0.18, 0.75), 8.5)):
            root, way = self.on_head(self.look.get(name, way))
            steps = np.arange(0, 20, 0.5)
            covered = steps[hair(root + steps[:, None] * way) < 0]
            long = min(1.1 * wide + 0.8 * (covered.max() if len(covered) else 0), 2.4 * wide)
            model.bone(name, "head", root - 3 * way, 10 * way)
            points, faces = ball(vec(0, 0, 0), wide, 28)
            side = np.cross(way, vec(0, 1, 0))
            side /= np.linalg.norm(side)
            # A round top on a short stem that gets wider toward the head.
            up = points[:, 2] + np.where(points[:, 2] > 0, long - wide, 0)
            flare = (1 + 0.25 * smooth(-up, -0.8 * long, 0))[:, None]
            points = root + flare * (points[:, :1] * side + points[:, 1:2] * np.cross(way, side)) + up[:, None] * way
            top = smooth(up / long, 0.0, 0.7)
            model.add((points, faces), linear("#ff6f66") * (0.85 * top)[:, None], name, skin=1 - 0.85 * top, blush=0.4 + 0.6 * top, rough=0.28)
            # A plaster on it, so it also shows between red hair.
            bump = lambda points, first=root, last=root + way * (long - wide), size=wide: sausage(points, first, last, 1.2 * size, size)
            ahead = way + vec(0, -0.9, 0)
            for turn in (0.9, -0.9) if name == "lump_l" else (0.5,):
                along = np.cos(turn) * side + np.sin(turn) * np.cross(way, side)
                plaster(model, bump, root + way * (long - wide) + wide * ahead / np.linalg.norm(ahead), ahead, along, 0.92 * wide, 0.27 * wide, name, off=0.7 * (turn < 0))

        # A black eye. It fades into the skin.
        aside, up, size = self.look["eyes"]
        rings, around = np.linspace(0, 1, 8), np.linspace(0, 2 * np.pi, 36, endpoint=False)
        far = np.repeat(rings, 36)
        turns = np.tile(around, 8)
        x = -aside + 1.62 * size * far * np.cos(turns) * (1 + 0.06 * np.sin(5 * turns))
        z = up - 0.12 * size + 1.62 * size * far * np.sin(turns)
        points = self.on_face(x, z, 0.05) - vec(0, 1, 0) * (0.45 * (1 - far**4))[:, None]
        faces, normals = facing_front(points, sheet(8, 36, True))
        fade = smooth(far, 0.72, 1.0)
        model.bone("black_eye", "head", self.on_face(-aside, up)[0] + vec(0, 3, 0), (0, -10, 0))
        model.add((points, faces), BRUISE * (1 - fade)[:, None], "black_eye", skin=fade, rough=0.5, normals=normals)

        # A plaster across the nose, where every head has room.
        nose = self.look["nose"]
        whole = lambda points: self.whole(points)
        over = vec(0, nose["tip"][1] - 20, HEAD + nose["tip"][2] + 0.45 * nose["size"][2])
        spot = cast(whole, over[None], vec(0, 1, 0))[0]
        model.bone("nose_plaster", "head", spot + vec(0, 4, 0), (0, -10, 0))
        plaster(model, whole, spot, vec(0, -1, 0.25), vec(1, 0, 0.22), nose["size"][0] + 6, 3.0, "nose_plaster")

        # Stars around it.
        model.bone("stars", "head", vec(0, 0, HEAD + 57), (0, 0, 15))
        for i in range(3):
            turn = 2 * np.pi * i / 3
            out, side = vec(np.cos(turn), np.sin(turn), 0), vec(-np.sin(turn), np.cos(turn), 0)
            corner = 0.5 * np.pi + np.pi * np.arange(10) / 5
            far = np.where(np.arange(10) % 2, 4.6, 9.6)
            middle = vec(0, 0, HEAD + 57) + 43 * out
            edge = middle + side * (far * np.cos(corner))[:, None] + vec(0, 0, 1) * (far * np.sin(corner))[:, None]
            points = np.concatenate([edge - 0.6 * out, edge + 0.6 * out, [middle - 3.4 * out, middle + 3.4 * out]])
            faces = []
            for a in range(10):
                b = (a + 1) % 10
                faces += [(a, b, 10 + b), (a, 10 + b, 10 + a), (20, b, a), (21, 10 + a, 10 + b)]
            faces = np.array(faces)
            # Corners stay sharp, so no triangle shares a point with another.
            model.add(outward_star(points, faces), GOLD, "stars", rough=0.3)
            model.add(tube(edge, 1.0, 6, closed=True), INK, "stars", rough=0.5)

    def add_mouth(self, name, wide, up=0.0, down=0.0, corners=0.0, lean=0.0, teeth=0, top_teeth=0.0, tongue="", wave=0.0, cheeks=0.0):
        """Every mouth is always there, on a bone of its own. The game shrinks the ones it doesn't
        need to nothing."""
        model, bone, level = self.model, f"mouth_{name}", self.look["mouth"]
        # On full cheeks it sits a little further out, because they are not always all the way full.
        face = lambda aside, height, off: self.on_face(aside, height, off + 0.6 * cheeks, cheeks)
        model.bone(bone, "head", face(0, level, 0)[0], (0, -10, 0))
        put = lambda mesh, color, where=bone, rough=0.5, **more: model.add(mesh, color, where, rough=rough, **more)
        middle = lambda t: level + corners * t * t + lean * t + wave * np.sin(11 * t)
        if up + down == 0:
            t = np.linspace(-1, 1, 20)
            put(tube(face(wide * t, middle(t), 0.1), 1.1 * (1 - 0.3 * t**4)), INK, rough=0.45)
            return
        round_ = lambda t: np.sqrt(np.maximum(1 - np.abs(t) ** 2.6, 0))
        high, low = (lambda t: middle(t) + up * round_(t)), (lambda t: middle(t) - down * round_(t))

        t = np.sin(np.linspace(-0.5 * np.pi, 0.5 * np.pi, 30))
        outline = np.concatenate([np.stack([wide * t, high(t)], -1), np.stack([wide * t, low(t)], -1)[-2:0:-1]])
        center = np.array([0.0, level + 0.5 * (up - down)])
        away = outline - center
        away /= np.linalg.norm(away, axis=1, keepdims=True)
        edge = outline + 0.8 * away
        flat = np.concatenate([center + (edge - center) * share for share in np.linspace(0.02, 1, 8)])
        points = face(flat[:, 0], flat[:, 1], 0.4)
        faces, normals = facing_front(points, sheet(8, len(outline), True))
        put((points, faces), MOUTH, rough=0.6, normals=normals)
        lip = tube(face(*(edge + 0.4 * away).T, 0.1), 0.95, 8, closed=True)
        put(lip, 0.0, skin=0.72, blush=0.3)

        def patch(first, last, bottom, upper, thick, color, rough, rows=8, columns=5, where=bone):
            t = np.repeat(np.linspace(first, last, rows), columns)
            share = np.tile(np.linspace(0, 1, columns), rows)
            rounded = (1 - np.abs(np.repeat(np.linspace(-1, 1, rows), columns)) ** 6) * (1 - np.abs(2 * share - 1) ** 6)
            height = bottom(t) + (np.maximum(upper(t), bottom(t) + 0.05) - bottom(t)) * share
            points = face(wide * t, height, 0.5) - vec(0, 1, 0) * (thick * rounded)[:, None]
            faces, normals = facing_front(points, sheet(rows, columns))
            put((points, faces), color, where, rough=rough, normals=normals)

        if teeth:
            edges = np.linspace(-0.96, 0.96, teeth + 1)
            half = lambda t: 0.5 * (high(t) + low(t))
            # One tooth can go missing, in the mouths that every head has.
            loose = f"tooth_{name}" if name != "calm" else bone
            if loose != bone:
                model.bone(loose, bone, face(0, level, 0)[0], (0, -6, 0))
            for i, (first, last) in enumerate(zip(edges[:-1] + 0.012, edges[1:] - 0.012)):
                patch(first, last, lambda t: half(t) + 0.22, high, 0.6, TOOTH, 0.25, where=loose if i == teeth // 2 else bone)
                patch(first, last, low, lambda t: half(t) - 0.22, 0.6, TOOTH, 0.25)
        if tongue == "in":
            hill = lambda t: low(t) + 0.42 * down * np.sqrt(np.maximum(1 - (t / 0.62) ** 2, 0))
            patch(-0.62, 0.62, low, hill, 1.0, TONGUE, 0.38, 18, 6)
        if top_teeth:
            patch(-0.9, 0.9, lambda t: high(t) - top_teeth * round_(t), high, 0.6, TOOTH, 0.25, 24)
        if tongue == "out":
            # Just over the lip. The owner asked for a small one.
            root = face(0, level - 0.45 * down, 0)[0]
            model.bone("tongue", bone, root, (1, -4, -4))
            path = root + vec(0, 1.5, 0.5, 0.3, -1.6, 0.2, 0.8, -3.6, -1.6, 1.2, -4.6, -4.6, 1.5, -4.6, -7.4).reshape(5, 3)
            share = np.linspace(0, 1, 16)
            path = np.stack([np.interp(share, np.linspace(0, 1, 5), path[:, axis]) for axis in range(3)], -1)
            for _ in range(4):
                path[1:-1] = 0.25 * path[:-2] + 0.5 * path[1:-1] + 0.25 * path[2:]
            put(tube(path, 2.5 + 0.7 * np.sin(2.6 * share), 12), TONGUE, "tongue", rough=0.38)


def build(name, thin):
    return Head(HEADS[name], thin).build()
