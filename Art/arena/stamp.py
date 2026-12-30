"""What's pressed into the cookie, all of it our own: scrolls that run into each other all over it, and
two big ones in the middle that bump like bellies.

Every scroll is as big as the others, so the pattern looks whole wherever the ring breaks.
"""
import numpy as np

from arena import floor
from shared.shapes import linear, vec

# The low part of the top, and the raised part. Feet stand at zero.
LOW, HIGH = -5.0, 0.0
DARK, SIDE, TOP = linear("#2a1914"), linear("#1c100c"), linear("#4d352c")

# How far apart the scrolls are, how many there are in the first circle around the middle, and how many
# circles. Six more in each circle keeps them as far apart as in the one before.
APART, FIRST, CIRCLES = 84.0, 12, 9
LINE = 7.2
# The two in the middle: how far out, how big, and how far in their lines go.
BIG_OUT, BIG, BIG_END = 57.0, 52.0, 17.0


# --- Raised shapes: points, triangles, and 1 for every point that's up ------------------


def circle(radius, count=24, middle=(0.0, 0.0)):
    turns = np.linspace(0, 2 * np.pi, count, endpoint=False)
    return np.stack([middle[0] + radius * np.cos(turns), middle[1] + radius * np.sin(turns)], -1)


def beside(path, closed):
    """Which way is to the right of a path, at every spot."""
    along = np.roll(path, -1, 0) - np.roll(path, 1, 0) if closed else np.gradient(path, axis=0)
    along /= np.maximum(np.linalg.norm(along, axis=1, keepdims=True), 1e-9)
    return np.stack([along[:, 1], -along[:, 0]], -1)


def line(path, wide=LINE):
    """A raised line with slanted sides."""
    side, count = beside(path, False), len(path)
    rows = [np.concatenate([path + side * off, np.full((count, 1), high)], 1) for off, high in
            ((wide / 2 + 2.2, LOW - 1), (wide / 2, HIGH), (-wide / 2, HIGH), (-wide / 2 - 2.2, LOW - 1))]
    return looks_up(np.concatenate(rows), floor.sheet(4, count), np.repeat([0.0, 1.0, 1.0, 0.0], count))


def bead(radius, middle, high=HIGH):
    """A round raised spot."""
    count = 18 if radius > 15 else 12 if radius > 8 else 9
    inner, outer = circle(radius, count, middle), circle(radius + 2, count, middle)
    points = np.concatenate([np.concatenate([outer, np.full((count, 1), LOW - 1)], 1), np.concatenate([inner, np.full((count, 1), high)], 1), [[*middle, high]]])
    around = np.arange(count)
    faces = np.concatenate([floor.sheet(2, count, True), np.stack([0 * around + 2 * count, around + count, (around + 1) % count + count], -1)])
    return looks_up(points, faces, np.repeat([0.0, 1.0], [count, count + 1]))


def looks_up(points, faces, raised):
    a, b, c = (points[faces[:, corner]] for corner in range(3))
    under = np.cross(b - a, c - a)[:, 2] < 0
    faces = faces.copy()
    faces[under] = faces[under][:, ::-1]
    return points, faces, raised


# --- Paths ------------------------------------------------------------------------------


def evenly(path, step):
    far = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
    spots = np.linspace(0, far[-1], max(int(round(far[-1] / step)), 4) + 1)
    return np.stack([np.interp(spots, far, path[:, side]) for side in (0, 1)], -1)


def fewer(path, step=2.5, longest=17.0, off=0.8):
    """The same path with as few spots as it needs. Never too long, or a break couldn't cut it well."""
    path = evenly(path, step)
    keep, start = [0], 0
    while start < len(path) - 1:
        end = start + 1
        while end + 1 < len(path) and (end + 1 - start) * step <= longest:
            whole, part = path[end + 1] - path[start], path[start + 1 : end + 1] - path[start]
            if np.abs(whole[0] * part[:, 1] - whole[1] * part[:, 0]).max() > off * np.linalg.norm(whole):
                break
            end += 1
        keep.append(end)
        start = end
    return path[keep]


def inside(paths):
    """Only what's on the floor."""
    result = []
    for path in paths:
        on = np.hypot(*path.T) < floor.WHOLE
        ends = np.flatnonzero(np.diff(np.concatenate([[0], on.astype(int), [0]])))
        result += [path[start:end] for start, end in zip(ends[::2], ends[1::2]) if end - start > 1]
    return result


def spiral(radius, start, turns, end):
    share = np.linspace(0, 1, int(16 * turns) + 2)
    far, turn = radius + (end - radius) * share**0.9, start - 2 * np.pi * turns * share
    return np.stack([far * np.cos(turn), far * np.sin(turn)], -1)


# --- The pattern ------------------------------------------------------------------------


def web():
    """Where the scrolls are, how big, and which ones run into each other. The first two are the big ones."""
    spots, sizes, circles = [(-BIG_OUT, 0.0), (BIG_OUT, 0.0)], [BIG, BIG], []
    for index in range(CIRCLES):
        count = FIRST + 6 * index
        circles.append(np.arange(len(spots), len(spots) + count))
        spots += [tuple(spot) for spot in circle(count * APART / (2 * np.pi), count)]
        sizes += [0.45 * APART] * count
    spots = np.array(spots)

    def nearest(spot, others, count, furthest=np.inf):
        far = np.linalg.norm(spots[others] - spots[spot], axis=1)
        return [(spot, others[index]) for index in np.argsort(far)[:count] if far[index] < furthest]

    pairs = [(0, 1)] + nearest(0, circles[0], 4) + nearest(1, circles[0], 4)
    for index, those in enumerate(circles):
        pairs += list(zip(those, np.roll(those, -1)))
        if index + 1 < CIRCLES:
            pairs += [pair for spot in those for pair in nearest(spot, circles[index + 1], 2, 1.1 * APART)]
    return spots, sizes, pairs


def runs_into(spots, sizes, one, other):
    """An S that uncurls from one scroll and curls up in the other."""
    way = spots[other] - spots[one]
    far, turn = np.linalg.norm(way), np.arctan2(way[1], way[0])
    lean = np.arccos(min((sizes[one] + sizes[other]) / far, 1.0))
    halves = []
    for scroll, start in ((one, turn - lean), (other, turn + np.pi - lean)):
        big = scroll < 2
        halves.append(spots[scroll] + spiral(sizes[scroll], start, 0.62 if big else 0.56, BIG_END if big else 9.0))
    return np.concatenate([halves[0][::-1], halves[1]])


def fill(paths):
    """Beads wherever there's room between the lines, the biggest gaps first."""
    taken = np.concatenate([evenly(path, 8.0) for path in paths])
    across = np.arange(-floor.WHOLE, floor.WHOLE, 8.0)
    spots = np.stack(np.meshgrid(across, across), -1).reshape(-1, 2)
    spots = spots[np.hypot(*spots.T) < floor.WHOLE - 10]
    room = np.concatenate([np.sqrt(((some[:, None] - taken[None]) ** 2).sum(-1).min(1)) for some in np.array_split(spots, 60)])
    result = []
    while room.max() > 15:
        best = room.argmax()
        size = min(room[best] - 9, 13.0)
        result.append(bead(size, spots[best]))
        room = np.minimum(room, np.linalg.norm(spots - spots[best], axis=1) - size)
    return result


def add_stamp(parts):
    spots, sizes, pairs = web()
    paths = inside([fewer(runs_into(spots, sizes, one, other)) for one, other in pairs])
    pieces = [line(path) for path in paths] + fill(paths)
    # The lines end under these.
    pieces += [bead(24 if index < 2 else 12.5, spot, HIGH + 0.5) for index, spot in enumerate(spots) if np.hypot(*spot) < floor.WHOLE - 10]
    # One mesh for all of them, or there would be hundreds of parts.
    starts = np.cumsum([0] + [len(points) for points, _, _ in pieces])
    points = np.concatenate([points for points, _, _ in pieces])
    faces = np.concatenate([faces + start for (_, faces, _), start in zip(pieces, starts)])
    raised = np.concatenate([raised for _, _, raised in pieces])[:, None]
    parts.add((points, faces), SIDE + (TOP - SIDE) * raised, "root", skin=np.maximum(floor.how_far(points), 0.0), rough=0.92)
