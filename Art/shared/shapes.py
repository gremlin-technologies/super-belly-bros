"""Soft shapes as formulas, and the meshes made from them.

A shape is a function that takes points and gives their distance to its surface, negative
inside. Joining two with `blend` melts them together like dough. Lengths are in centimeters.
"""
import numpy as np
from skimage import measure


def vec(*values):
    return np.array(values, float)


def smooth(value, low, high):
    """0 up to `low`, 1 from `high`, and a soft S in between."""
    share = np.clip((value - low) / (high - low), 0.0, 1.0)
    return share * share * (3.0 - 2.0 * share)


def linear(code):
    """A color like #ffe9cc as the amounts of light Unreal works with."""
    values = np.array([int(code[i : i + 2], 16) for i in (1, 3, 5)]) / 255.0
    return np.where(values <= 0.04045, values / 12.92, ((values + 0.055) / 1.055) ** 2.4)


# --- Shapes ---------------------------------------------------------------------------


def egg(points, middle, radii):
    offset = points - np.asarray(middle, float)
    radii = np.asarray(radii, float)
    near = np.sqrt(((offset / radii) ** 2).sum(-1))
    slope = np.sqrt(((offset / radii**2) ** 2).sum(-1))
    return np.where(slope < 1e-9, -radii.min(), near * (near - 1.0) / np.maximum(slope, 1e-9))


def sausage(points, start, end, start_radius, end_radius):
    start, end = np.asarray(start, float), np.asarray(end, float)
    along = end - start
    share = np.clip(((points - start) @ along) / max(along @ along, 1e-9), 0.0, 1.0)
    share = 0.5 * share + 0.5 * share * share * (3.0 - 2.0 * share)
    return np.linalg.norm(points - start - share[..., None] * along, axis=-1) - (
        start_radius + (end_radius - start_radius) * share
    )


def blend(first, second, width):
    near = np.maximum(width - np.abs(first - second), 0.0) / width
    return np.minimum(first, second) - near**3 * width / 6.0


def box(points, middle, sizes, round_):
    """A box with round edges. The sizes go from its middle to its sides."""
    offset = np.abs(points - np.asarray(middle, float)) - (np.asarray(sizes, float) - round_)
    return np.linalg.norm(np.maximum(offset, 0.0), axis=-1) + np.minimum(offset.max(-1), 0.0) - round_


def strand(points, knots, radii, width=2.0):
    """A soft rope through some knots."""
    result = None
    for start, end, first, last in zip(knots[:-1], knots[1:], radii[:-1], radii[1:]):
        start, along = np.asarray(start, float), np.asarray(end, float) - np.asarray(start, float)
        share = np.clip(((points - start) @ along) / max(along @ along, 1e-9), 0.0, 1.0)
        piece = np.linalg.norm(points - start - share[..., None] * along, axis=-1) - (first + (last - first) * share)
        result = piece if result is None else blend(result, piece, width)
    return result


def overlap(first, second, width):
    """What two shapes share, with a soft edge."""
    return -blend(-first, -second, width)


def slope(shape, points, step=0.2):
    sides = [shape(points + step * axis) - shape(points - step * axis) for axis in np.eye(3)]
    result = np.stack(sides, -1)
    return result / np.maximum(np.linalg.norm(result, axis=1, keepdims=True), 1e-9)


def onto(shape, points, rounds=4):
    """Moves points to the surface, the shortest way."""
    points = points.copy()
    for _ in range(rounds):
        points -= slope(shape, points) * np.clip(shape(points), -4.0, 4.0)[:, None]
    return points


def cast(shape, start, way, rounds=90):
    """Where rays first meet the surface."""
    far = np.zeros(len(start))
    for _ in range(rounds):
        far += np.clip(0.8 * shape(start + way * far[:, None]), -5.0, 20.0)
    return start + way * far[:, None]


# --- Meshes ---------------------------------------------------------------------------


def skin(shape, low, high, size):
    """The surface of a shape as triangles about `size` across."""
    axes = [np.arange(a, b + size, size) for a, b in zip(low, high)]
    grid = np.stack(np.meshgrid(*axes, indexing="ij"), -1)
    volume = np.stack([shape(layer.reshape(-1, 3)).reshape(layer.shape[:2]) for layer in grid])
    points, faces, _, _ = measure.marching_cubes(volume, 0.0, spacing=(size,) * 3)
    return onto(shape, points + vec(*low), 3), faces


def divide(points, faces, line):
    """Cuts a mesh along a line, where `line` goes from less than 0 to more. The two sides share no
    points, so each can have a color of its own with a clean edge. Returns the new mesh and which side
    each point is on."""
    values = line(points)
    where, starts, sides, result = [], {}, [], []

    def point(first, second, side):
        """A corner, or the spot between two of them where the line crosses."""
        key = (min(first, second), max(first, second), side)
        if key not in starts:
            starts[key] = len(where)
            low, high = key[:2]
            share = 0.0 if low == high else values[low] / (values[low] - values[high])
            where.append((low, high, share))
            sides.append(side)
        return starts[key]

    above = values > 0
    for face in faces.tolist():
        for side in (False, True):
            corners = []
            for a, b in zip(face, face[1:] + face[:1]):
                if above[a] == side:
                    corners.append(point(a, a, side))
                if above[a] != above[b]:
                    corners.append(point(a, b, side))
            result += [(corners[0], corners[i], corners[i + 1]) for i in range(1, len(corners) - 1)]
    low, high, share = (np.array(values) for values in zip(*where))
    new = points[low] + (points[high] - points[low]) * share[:, None]
    return new, np.array(result), np.array(sides)


def sheet(rows, columns, around=False):
    """The triangles of a grid of points, row by row. `around` joins the last column to the first."""
    faces = []
    for row in range(rows - 1):
        for column in range(columns if around else columns - 1):
            after = (column + 1) % columns
            a, b = row * columns + column, row * columns + after
            c, d = a + columns, b + columns
            faces += [(a, c, d), (a, d, b)]
    return np.array(faces)


def outward(points, faces):
    """Turns a closed mesh right side out."""
    a, b, c = (points[faces[:, i]] for i in range(3))
    return faces if np.einsum("ij,ij->i", a, np.cross(b, c)).sum() > 0 else faces[:, ::-1]


def ball(middle, radii, around=24, turn=np.eye(3)):
    down = np.linspace(0.0, np.pi, around // 2 + 1)
    turns = np.linspace(0.0, 2.0 * np.pi, around, endpoint=False)
    points = np.stack(
        [
            np.outer(np.sin(down), np.cos(turns)),
            np.outer(np.sin(down), np.sin(turns)),
            np.outer(np.cos(down), np.ones(around)),
        ],
        -1,
    ).reshape(-1, 3)
    points = points * np.broadcast_to(radii, 3) @ turn.T
    return points + np.asarray(middle, float), outward(points, sheet(len(down), around, True))


def tube(path, radius, around=10, closed=False):
    """A rope along a path, with round ends."""
    path = np.asarray(path, float)
    count = len(path)
    radius = np.broadcast_to(radius, count).astype(float)
    ways = np.roll(path, -1, 0) - np.roll(path, 1, 0) if closed else np.gradient(path, axis=0)
    ways /= np.linalg.norm(ways, axis=1, keepdims=True)
    side = np.cross(ways[0], vec(0.31, 0.2, 0.9))
    sides = []
    for way in ways:
        side = side - way * (side @ way)
        side = side / np.linalg.norm(side)
        sides.append(side)
    sides = np.array(sides)
    others = np.cross(ways, sides)
    if closed:
        path, radius, sides, others = (np.concatenate([a, a[:1]]) for a in (path, radius, sides, others))
    else:
        # The ends close in quarter circles.
        bend = np.linspace(0.0, 0.5 * np.pi, 5)[1:]
        front = [path[0] - ways[0] * radius[0] * np.sin(b) for b in bend[::-1]]
        back = [path[-1] + ways[-1] * radius[-1] * np.sin(b) for b in bend]
        small = np.maximum(np.cos(bend), 0.01)
        path = np.concatenate([front, path, back])
        radius = np.concatenate([radius[0] * small[::-1], radius, radius[-1] * small])
        sides = np.concatenate([[sides[0]] * 4, sides, [sides[-1]] * 4])
        others = np.concatenate([[others[0]] * 4, others, [others[-1]] * 4])
    turns = np.linspace(0.0, 2.0 * np.pi, around, endpoint=False)
    rings = path[:, None] + radius[:, None, None] * (
        np.cos(turns)[None, :, None] * sides[:, None] + np.sin(turns)[None, :, None] * others[:, None]
    )
    return rings.reshape(-1, 3), sheet(len(path), around, True)[:, ::-1]


def shell(middle, radius, upper, around=24):
    """Half a hollow ball with a soft rim: an eyelid."""
    down = np.linspace(0.0, 0.5 * np.pi, around // 2)
    turns = np.linspace(0.0, 2.0 * np.pi, around, endpoint=False)
    sign = 1.0 if upper else -1.0
    points = radius * np.stack(
        [
            np.outer(np.sin(down), np.cos(turns)),
            np.outer(np.sin(down), np.sin(turns)),
            sign * np.outer(np.cos(down), np.ones(around)),
        ],
        -1,
    ).reshape(-1, 3)
    faces = sheet(len(down), around, True)
    if not upper:
        faces = faces[:, ::-1]
    rim = 0.985 * radius * np.stack([np.cos(turns), np.sin(turns), 0.0 * turns], -1)
    rim_points, rim_faces = tube(rim, 0.055 * radius, 8, closed=True)
    return np.concatenate([points, rim_points]) + middle, np.concatenate([faces, rim_faces + len(points)])


def turned(profile, around=64, wobble=None):
    """What a potter makes: a line of (how far out, how high) turned around the Z axis. `wobble`
    takes the angles and says how much further out each spot goes. Closed at the axis when the line
    starts and ends there. The front is outside when the line goes from the bottom to the top."""
    turns = np.linspace(0.0, 2.0 * np.pi, around, endpoint=False)
    out = np.array([where[0] for where in profile], float)[:, None] + (0.0 if wobble is None else wobble(turns))
    high = np.array([where[1] for where in profile], float)[:, None] + 0.0 * turns
    points = np.stack([out * np.cos(turns), out * np.sin(turns), high], -1).reshape(-1, 3)
    return points, sheet(len(profile), around, True)[:, ::-1]


def turn_about(axis, degrees):
    """A turn about X, Y or Z."""
    a, b = [(1, 2), (2, 0), (0, 1)]["xyz".index(axis)]
    turn = np.eye(3)
    angle = np.radians(degrees)
    turn[a, a] = turn[b, b] = np.cos(angle)
    turn[b, a], turn[a, b] = np.sin(angle), -np.sin(angle)
    return turn
