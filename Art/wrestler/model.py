"""What every wrestler shares: the skeleton, and the belly under the clothes.

Heads, bodies and shoes are models of their own, and any of them go together, because their
joints are here and not in them. A wrestler stands on zero, faces -Y and is about 200 tall, in
centimeters. Its left is +X."""
import numpy as np

from shared.parts import Parts
from shared.shapes import blend, egg, linear, onto, sausage, smooth, vec

INK = vec(0.035, 0.014, 0.016)
PAPER = linear("#fff6e6")
GOLD = linear("#ffd45c")

PELVIS, SPINE, BELLY, NECK = vec(0, 0, 45), vec(0, 0, 66), vec(0, -12, 80), vec(0, 2, 128)
# The left ones. SumoActing.cpp has the same, and the test Sumo.Wrestler compares them. The arms
# start away from the belly, or the two would melt together.
SHOULDER, ELBOW, HAND = vec(31, 3, 113), vec(55.7, 3, 103), vec(77.3, -2.5, 92)
HIP, ANKLE = vec(19, 0, 46), vec(21, 2, 15)
# Where a head stands on its neck.
HEAD = 140.0
ARM = 6.6


class Model(Parts):
    """Starts with the bones that every part of a wrestler hangs on."""

    def __init__(self):
        super().__init__()
        self.bone("root", None, (0, 0, 0), (0, 0, 15))
        self.bone("pelvis", "root", PELVIS, (0, 0, 21))
        self.bone("spine", "pelvis", SPINE, (0, 0, 60))


# --- The body under the clothes -------------------------------------------------------


def torso(points):
    # The belly reaches 75 in front of the middle, which is belly_radius in Tuning/default.json.
    return blend(egg(points, (0, -19, 80), (53, 56, 47)), egg(points, (0, 5, 109), (31, 24, 22)), 13)


def arms(points, wider=0.0, part=1.0):
    """Both arms, or only the first part of the upper ones."""
    points = np.concatenate([np.abs(points[..., :1]), points[..., 1:]], -1)
    end = SHOULDER + (ELBOW - SHOULDER) * min(part, 1.0)
    upper = sausage(points, SHOULDER * vec(0.85, 1, 1), end, 1.12 * ARM + wider, ARM + wider)
    if part <= 1.0:
        return upper
    end = ELBOW + (HAND - ELBOW) * (part - 1.0)
    return blend(upper, sausage(points, ELBOW, end, ARM + wider, 0.92 * ARM + wider), 5)


def legs(points, wider=0.0):
    points = np.concatenate([np.abs(points[..., :1]), points[..., 1:]], -1)
    return sausage(points, HIP, ANKLE, 11.5 + wider, 8.5 + wider)


def hands(points):
    p = np.concatenate([np.abs(points[..., :1]), points[..., 1:]], -1)
    way = (HAND - ELBOW) / np.linalg.norm(HAND - ELBOW)
    ahead = vec(0, -1, 0) + way * way[1]
    ahead /= np.linalg.norm(ahead)
    aside = np.cross(way, ahead)
    middle = HAND + 6.5 * way
    result = egg((p - middle) @ np.stack([aside, ahead, way], -1), (0, 0, 0), (6.2, 10, 9))
    # Three fingers and a thumb.
    for place, out in ((-7, 14.0), (0, 15.6), (7, 14.0)):
        finger = sausage(p, middle + ahead * place + way * 5, middle + ahead * place * 1.4 + way * out, 4.3, 3.9)
        result = blend(result, finger, 2.2)
    return blend(result, sausage(p, middle + ahead * 6 - way * 2.5, middle + ahead * 17 + way * 2.5, 4.3, 3.8), 2.5)


def body_weights(points, sleeves=True):
    """How much each bone moves each point, on the body and on any clothes. Clothes without sleeves
    don't follow the arms."""
    aside, depth, height = points.T
    pelvis = 1 - smooth(height, 46, 72)
    belly = 0.85 * (1 - pelvis) * smooth(-depth, 8, 45) * (1 - smooth(height, 96, 118))
    weights = {"pelvis": pelvis, "spine": 1 - pelvis - belly, "belly": belly}

    left = np.stack([np.abs(aside), depth, height], -1)
    onto_arm = smooth(torso(points) - arms(points, part=2.0), -2, 5)
    # The thumbs come close to the belly, and still belong to the hands.
    onto_arm = np.maximum(onto_arm, 1 - smooth(hands(points), 1, 3)) * smooth(
        (left - SHOULDER) @ (ELBOW - SHOULDER) / np.linalg.norm(ELBOW - SHOULDER), -1, 11
    )
    onto_arm = onto_arm * sleeves
    bend = (HAND - SHOULDER) / np.linalg.norm(HAND - SHOULDER)
    middle = (ELBOW - SHOULDER) @ bend
    lower = smooth((left - SHOULDER) @ bend, middle - 7, middle + 7)
    onto_leg = smooth(torso(points) - legs(points), -4, 8) * (1 - smooth(height, 34, 48))
    foot = 1 - smooth(height, 13, 24)
    rest = (1 - onto_arm) * (1 - onto_leg)
    weights = {bone: share * rest for bone, share in weights.items()}
    for side, name in ((1, "l"), (-1, "r")):
        here = aside * side > 0
        weights[f"upperarm_{name}"] = here * onto_arm * (1 - lower)
        weights[f"lowerarm_{name}"] = here * onto_arm * lower
        weights[f"thigh_{name}"] = here * (1 - onto_arm) * onto_leg * (1 - foot)
        weights[f"foot_{name}"] = here * (1 - onto_arm) * onto_leg * foot
    return weights


def belly_shapes(points, weights=None):
    """How far each point goes when the belly swells, gets mega or is pressed flat. Clothes go along
    with the skin right under them, so nothing sinks in or comes loose, and arms and legs stay."""
    weights = body_weights(points) if weights is None else weights
    limbs = sum(share for bone, share in weights.items() if bone[-2:] in ("_l", "_r"))
    away = (1 - np.minimum(limbs, 1)) * (1 - smooth(torso(points), 16, 30))
    points = onto(torso, points, 8)
    aside, depth, height = points.T
    here = away * smooth(height, 18, 62) * (1 - smooth(height, 66, 128))
    out = (points - vec(0, 0, 74)) * vec(1, 1, 0.45)
    out /= np.linalg.norm(out, axis=1, keepdims=True)
    swell = 15.0 * here * (0.45 + 0.55 * smooth(-depth, -30, 35))
    # A mega belly is wide, round and low. MegaReach in SumoShow.cpp is how far it comes forward.
    lower = smooth(80 - height, 0, 30)
    ahead = smooth(-depth, -30, 30)
    mega = away[:, None] * np.stack([
        0.40 * aside * smooth(height, 20, 50) * (1 - smooth(height, 84, 126)),
        0.25 * (depth + 19) * ahead * smooth(height, 24, 56) * (1 - smooth(height, 88, 130)),
        0.30 * (height - 80) * (lower * smooth(height, 20, 36) + 0.45 * (1 - lower) * ahead * (1 - smooth(height, 104, 130))),
    ], -1)
    flat = here * smooth(-depth, -20, 40)
    pressed = np.stack([0.14 * flat * aside, -0.30 * flat * np.minimum(depth, 0), 0.10 * flat * (height - 80)], -1)
    return {"belly_bulge": swell[:, None] * out, "belly_mega": mega, "belly_squash": pressed}


def add_limb_bones(model, names):
    for side, name in ((1, "l"), (-1, "r")):
        flip = vec(side, 1, 1)
        if "arms" in names:
            model.bone(f"upperarm_{name}", "spine", SHOULDER * flip, (ELBOW - SHOULDER) * flip)
            model.bone(f"lowerarm_{name}", f"upperarm_{name}", ELBOW * flip, (HAND - ELBOW) * flip)
        model.bone(f"thigh_{name}", "pelvis", HIP * flip, (ANKLE - HIP) * flip)
        model.bone(f"foot_{name}", f"thigh_{name}", ANKLE * flip, vec(4, -18, -8) * flip)
