"""People who watch: the wrestlers' own heads, bodies and shoes, with far fewer triangles.

They're one model, so nothing on them moves by itself. Whoever cheers was built with the arms up.
"""
import numpy as np

from shared.shapes import ball, blend, linear, onto, overlap, tube, vec
from shared.shapes import skin as surface
from wrestler import heads, model, shoes

SKINS = ("#f6bd97", "#8a5638", "#ffd8bd", "#d1935f", "#5f3a28", "#c79a6b")
HAIRS = ("#4a2a1a", "#22202c", "#c2492a", "#f0b83a", "#e9e4da", "#6a4a8a", "#2a7d7a")
# What a player's color would dye. None of these is as bright as a player's.
CLOTHES = ("#8a6f9e", "#6b87a5", "#a5707f", "#6f9a8c", "#b0936a", "#7d7bb0", "#a8574c", "#5d8a62", "#c2a24e")
MOUTHS = ("mouth_laugh", "mouth_shock", "mouth_laugh", "mouth_calm")


def turn_from(a, b):
    """The turn that takes one direction to another."""
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    axis, cosine = np.cross(a, b), a @ b
    cross = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
    return np.eye(3) + cross + cross @ cross / (1 + cosine)


def facing(points, faces):
    """Which way each point faces, from the triangles around it."""
    a, b, c = (points[faces[:, corner]] for corner in range(3))
    flat, normals = np.cross(b - a, c - a), np.zeros_like(points)
    for corner in range(3):
        np.add.at(normals, faces[:, corner], flat)
    return normals / np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-9)


def fewer(part, count, thin):
    """The part with about this many triangles. Each point takes everything from the nearest old one."""
    points = part["points"]
    left, faces = (points, part["faces"]) if len(part["faces"]) <= count else thin(points, part["faces"], count)
    nearest = np.concatenate([((some[:, None] - points[None]) ** 2).sum(-1).argmin(1) for some in np.array_split(left, max(len(left) // 40, 1))])
    result = {name: part[name][nearest] for name in ("color", "player", "skin", "hair", "rough", "blush")}
    return dict(result, points=left, faces=faces, weights={bone: share[nearest] for bone, share in part["weights"].items()})


def rounder(part, around):
    """An eye or a pupil as a plain ball in the same place."""
    low, high = part["points"].min(0), part["points"].max(0)
    points, faces = ball((low + high) / 2, (high - low) / 2, around)
    same = {name: np.broadcast_to(part[name].mean(0), (len(points), *part[name].shape[1:])) for name in ("color", "player", "skin", "hair", "rough", "blush")}
    return dict(same, points=points, faces=faces, weights={"head": np.ones(len(points))})


class Wardrobe:
    """Every head and every body once, already thinned."""

    def __init__(self, thin):
        self.heads, self.bodies = [], []
        for name in heads.HEADS:
            parts = {}
            for part in heads.build(name, thin):
                parts.setdefault(next(iter(part["weights"])), []).append(part)
            skull, hair = parts["spine"][0], parts["head"][0]
            face = [fewer(skull, 180, thin), fewer(hair, 160, thin)]
            for side in "lr":
                face += [rounder(parts[f"eye_{side}"][0], 8), rounder(parts[f"gaze_{side}"][0], 6), fewer(parts[f"brow_{side}"][0], 20, thin)]
            mouths = {}
            for mouth in set(MOUTHS):
                pieces = sorted(parts[mouth], key=lambda part: -len(part["faces"]))[:2] if mouth != "mouth_laugh" else parts[mouth]
                mouths[mouth] = [fewer(part, 50 if len(part["faces"]) > 300 else 16, thin) for part in pieces]
            self.heads.append((face, mouths))
        feet = [fewer(part, 44, thin) for part in shoes.build("Sneakers", thin)[:2]]
        self.bodies = [clothes + feet for clothes in outfits(thin)]


# A box around a body, without the head.
LOW, HIGH = (-100, -82, 8), (100, 44, 146)
PAPER = linear("#e8ddd0")


def outfits(thin):
    """The wrestlers' belly in simple clothes. Each piece is a closed shape around the one under it."""
    body = lambda p, inward=0.0: blend(blend(blend(model.torso(p) + inward, model.arms(p, part=2.0), 5), model.hands(p), 3), model.legs(p), 6)
    shirt = lambda p, off: blend(model.torso(p) - off, model.arms(p, off, 0.55), 5)
    trousers = lambda p, off: blend(model.torso(p) - off, model.legs(p, off), 8)
    under = lambda p, high: p[..., 2] - high
    over = lambda p, low: low - p[..., 2]
    # Higher in front, where the belly is.
    waist = lambda p, front, back: p[..., 2] - (back + (front - back) * np.clip((20 - p[..., 1]) / 80, 0, 1))

    def piece(shape, count, **colors):
        points, faces = thin(*surface(shape, LOW, HIGH, 5.0), count)
        points = onto(shape, points, 2)
        part = dict(points=points, faces=faces, weights=model.body_weights(points), rough=np.full(len(points), 0.7))
        for name in ("player", "skin", "hair", "blush"):
            part[name] = np.full(len(points), colors.get(name, 0.0))
        part["color"] = np.broadcast_to(colors.get("color", vec(0, 0, 0)), points.shape)
        return part

    skin = piece(body, 290, skin=1.0)
    # Under a long shirt it's thinner, or its corners would show through.
    covered = piece(lambda p: body(p, 7.0), 240, skin=1.0)
    straps = []
    for side in (-1, 1):
        path = onto(lambda p: model.torso(p) - 3, vec((21 * side, -66, 92), (20 * side, -48, 108), (18 * side, -20, 128), (17 * side, 12, 132), (18 * side, 28, 112)), 6)
        points, faces = tube(path, 4.5, 6)
        same = {name: np.zeros(len(points)) for name in ("skin", "hair", "blush")}
        straps.append(dict(same, points=points, faces=faces, player=np.ones(len(points)), color=np.zeros_like(points), rough=np.full(len(points), 0.7), weights={"spine": np.ones(len(points))}))
    short = piece(lambda p: overlap(shirt(p, 3.0), -waist(p, 92, 74), 3), 230, player=1.0)
    shorts = piece(lambda p: overlap(trousers(p, 2.5), waist(p, 50, 72), 3), 170, color=PAPER)
    long = piece(lambda p: overlap(shirt(p, 3.0), over(p, 60.7), 3), 230, player=1.0)
    jeans = piece(lambda p: overlap(trousers(p, 3.6), under(p, 63.4), 3), 170, color=linear("#4a5670"))
    dungarees = piece(lambda p: overlap(trousers(p, 3.0), waist(p, 98, 80), 3), 250, player=1.0)
    return [skin, short, shorts], [covered, long, jeans], [skin, dungarees, *straps]


def person(wardrobe, rng, shoes_show=True):
    """(points, faces, color, rough, normals) of everything someone is made of. They stand on zero and
    face -Y. A mouth is nearly flat, so it says itself where its front is.
    Whoever stands in the back needs no shoes."""
    face, mouths = wardrobe.heads[rng.randint(len(wardrobe.heads))]
    body = wardrobe.bodies[rng.randint(len(wardrobe.bodies))]
    skin, hair, clothes = (linear(colors[rng.randint(len(colors))]) for colors in (SKINS, HAIRS, CLOTHES))
    mouth = MOUTHS[rng.randint(len(MOUTHS))]
    turns = {}
    for side, name in ((1, "l"), (-1, "r")):
        flip = vec(side, 1, 1)
        # Up in the air, on the belly, or somewhere in between.
        up = rng.uniform(0.75, 1.0) if rng.rand() < 0.62 else rng.uniform(-0.55, 0.0)
        out = np.sqrt(1 - up**2)
        way = vec(side * (0.35 + 0.65 * out), -0.25, up)
        upper = turn_from((model.ELBOW - model.SHOULDER) * flip, way)
        lower = turn_from(upper @ ((model.HAND - model.ELBOW) * flip), way + vec(-0.35 * side, -0.35, 0.5 * (up > 0)))
        shoulder, elbow = model.SHOULDER * flip, model.ELBOW * flip
        turns[f"upperarm_{name}"] = lambda points, turn=upper, start=shoulder: (points - start) @ turn.T + start
        turns[f"lowerarm_{name}"] = lambda points, a=upper, b=lower, start=shoulder, bend=elbow: (
            (points - bend) @ (b @ a).T + (bend - start) @ a.T + start
        )
    result = []
    for index, part in enumerate(mouths[mouth] + face + (body if shoes_show else body[:-2])):
        points, total = np.zeros_like(part["points"]), sum(part["weights"].values())
        for bone, share in part["weights"].items():
            points += (share / total)[:, None] * turns.get(bone, lambda points: points)(part["points"])
        blush = 1 + part["blush"][:, None] * (vec(1.1, 0.66, 0.6) - 1)
        color = part["color"] + part["skin"][:, None] * skin * blush + part["hair"][:, None] * hair + part["player"][:, None] * clothes
        normals = facing(points, part["faces"]) if index < len(mouths[mouth]) else None
        result.append((points, part["faces"], np.clip(color, 0, 1), part["rough"], normals))
    return result
