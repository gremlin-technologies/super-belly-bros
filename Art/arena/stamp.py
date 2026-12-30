"""What's pressed into the cookie, all of it our own: two bellies that bump in the middle, and around
them bellies, footprints and little bursts like the ones behind the words."""
import numpy as np

from arena import floor
from shared.shapes import linear, vec

# The low part of the top, and the raised part. Feet stand at zero.
LOW, HIGH = -5.0, 0.0
DARK, SIDE, TOP = linear("#2a1914"), linear("#1c100c"), linear("#4d352c")


def circle(radius, count=24, middle=(0.0, 0.0), squash=(1.0, 1.0)):
    turns = np.linspace(0, 2 * np.pi, count, endpoint=False)
    return np.stack([middle[0] + squash[0] * radius * np.cos(turns), middle[1] + squash[1] * radius * np.sin(turns)], -1)


def burst(radius, spikes=9, seed=0):
    """A comic burst. No two spikes are the same."""
    rng = np.random.RandomState(seed)
    turns = (np.arange(2 * spikes) + 0.35 * rng.uniform(-1, 1, 2 * spikes)) * np.pi / spikes
    far = np.where(np.arange(2 * spikes) % 2 == 0, rng.uniform(0.82, 1.0, 2 * spikes), rng.uniform(0.5, 0.6, 2 * spikes)) * radius
    return np.stack([far * np.cos(turns), far * np.sin(turns)], -1)


def beside(path, closed=True):
    """Which way is to the right of a path, at every spot."""
    along = np.roll(path, -1, 0) - np.roll(path, 1, 0) if closed else np.gradient(path, axis=0)
    along /= np.maximum(np.linalg.norm(along, axis=1, keepdims=True), 1e-9)
    return np.stack([along[:, 1], -along[:, 0]], -1)


def ridge(path, wide, closed=True):
    """A raised line with slanted sides."""
    side, count = beside(path, closed), len(path)
    rows = [np.concatenate([path + side * off, np.full((count, 1), high)], 1) for off, high in
            ((wide / 2 + 2.2, LOW - 1), (wide / 2, HIGH), (-wide / 2, HIGH), (-wide / 2 - 2.2, LOW - 1))]
    return finish(np.concatenate(rows), floor.sheet(4, count, closed), np.repeat([0, 1, 1, 0], count))


def bump(outline):
    """A raised shape, filled."""
    count, middle = len(outline), outline.mean(0)
    way = beside(outline)
    way *= np.sign(np.sum(way * (outline - middle)))
    rows = [np.concatenate([outline + 2.0 * way, np.full((count, 1), LOW - 1)], 1), np.concatenate([outline, np.full((count, 1), HIGH)], 1), [[*middle, HIGH]]]
    around = np.arange(count)
    faces = np.concatenate([floor.sheet(2, count, True), np.stack([0 * around + 2 * count, around + count, (around + 1) % count + count], -1)])
    return finish(np.concatenate(rows), faces, np.repeat([0, 1], [count, count + 1]))


def finish(points, faces, raised):
    a, b, c = (points[faces[:, corner]] for corner in range(3))
    under = np.cross(b - a, c - a)[:, 2] < 0
    faces = faces.copy()
    faces[under] = faces[under][:, ::-1]
    return points, faces, raised


def belly():
    return [ridge(circle(25, 22), 6), bump(circle(5.5, 10))]


def foot(side):
    sole = circle(1, 18) * vec(11, 19)[:2] + np.stack([0.0 * np.arange(18), np.zeros(18)], -1)
    # Narrow in the middle, like a foot.
    sole[:, 0] *= 1 - 0.28 * np.exp(-(((sole[:, 1] + 3) / 6) ** 2))
    toes = [bump(circle(size, 8, (side * across, up))) for across, up, size in ((-8.5, 24, 5.6), (0.5, 27.5, 4.4), (8, 25, 3.8), (13.5, 19.5, 3.2))]
    return [bump(sole)] + toes


def feet():
    result = []
    for side, up in ((-1, 7), (1, -9)):
        for points, faces, raised in foot(side):
            result.append((points * vec(0.82, 0.82, 1) + vec(16 * side, up - 4, 0), faces, raised))
    return result


def small_burst(seed):
    return [ridge(burst(29, 9, seed), 5), bump(burst(11, 7, seed + 50))]


def emblem():
    """Two round bellies, flat where they meet, on four feet, and it bangs."""
    result = []
    for side in (-1, 1):
        body = circle(47, 40, (side * 48, 6))
        body[:, 0] = side * np.maximum(side * body[:, 0], 6.0)
        result.append(ridge(body, 8))
        result.append(bump(circle(6, 12, (side * 24, 2))))
        # Eyes and a grin, further back.
        result += [bump(circle(4.4, 9, (side * across, 27))) for across in (44, 60)]
        grin = np.linspace(np.pi * 1.12, np.pi * 1.88, 11)
        result.append(ridge(np.stack([side * 52 + 13 * np.cos(grin), 17 + 13 * np.sin(grin)], -1), 4.5, closed=False))
        for across in (34, 62):
            result.append(bump(circle(1, 14, (side * across, -50), (11, 7.5))))
    for x, y, long, turn in ((0, 52, 13, 90), (-17, 49, 10, 118), (17, 49, 10, 62), (0, -41, 10, 270), (-13, -39, 7, 240), (13, -39, 7, 300)):
        way = vec(np.cos(np.radians(turn)), np.sin(np.radians(turn)))
        aside = vec(way[1], -way[0])
        result.append(bump(np.stack([vec(x, y) - 2.2 * aside, vec(x, y) + 2.2 * aside, vec(x, y) + long * way + 4 * aside, vec(x, y) + long * way - 4 * aside])))
    return result


# How far out each row is, how many there are in it, and what takes turns. They leave room for the rim
# of the rings for two, three and four players.
ROWS = ((172.0, 12, "bf"), (260.0, 20, "xb"), (350.0, 26, "fx"), (455.0, 34, "bxf"), (560.0, 42, "xbf"))
LINES = ((122.0, 7.0), (216.0, 5.0), (305.0, 5.0), (416.0, 5.0), (521.0, 5.0))


def add_stamp(parts):
    pieces = emblem()
    for far, wide in LINES:
        pieces.append(ridge(circle(far, int(far / 3.6)), wide))
    for index, (far, count, kinds) in enumerate(ROWS):
        for place in range(count):
            kind = kinds[place % len(kinds)]
            shape = belly() if kind == "b" else feet() if kind == "f" else small_burst(17 * index + place)
            turn = 2 * np.pi * (place + 0.5 * (index % 2)) / count
            ahead, aside = vec(np.cos(turn), np.sin(turn), 0), vec(np.sin(turn), -np.cos(turn), 0)
            for points, faces, raised in shape:
                pieces.append((points[:, :1] * aside + points[:, 1:2] * ahead + points[:, 2:] * vec(0, 0, 1) + far * ahead, faces, raised))
    # One mesh for all of them, or there would be hundreds of parts.
    starts = np.cumsum([0] + [len(points) for points, _, _ in pieces])
    points = np.concatenate([points for points, _, _ in pieces])
    faces = np.concatenate([faces + start for (_, faces, _), start in zip(pieces, starts)])
    raised = np.concatenate([raised for _, _, raised in pieces])[:, None]
    # They look up, a bit to the side along the slope, so the light finds the edges.
    parts.add((points, faces), SIDE + (TOP - SIDE) * raised, "root", skin=np.maximum(floor.how_far(points), 0.0), rough=0.92)
