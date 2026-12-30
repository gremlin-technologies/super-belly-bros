"""A plain ring of clay with a rope around it, in a hall full of people."""
import numpy as np

from arena import crowd, floor
from shared.parts import Parts
from shared.shapes import ball, box, linear, outward, sheet, skin, smooth, tube, turn_about, turned, vec

INK = linear("#1c1420")
CLAY = linear("#d9a06b")
CLAY_DARK = linear("#a8683f")
CHALK = linear("#fff4e2")
ROPE, ROPE_DARK = linear("#f3d79a"), linear("#c08a3e")

# In centimeters, for the ring of two players. SumoStage.cpp has the first one as well.
GROUND = -140.0
# How far out each row of seats is, how high its floor, and how bright it is there.
ROWS = ((850.0, -128.0, 0.52), (1000.0, -52.0, 0.42), (1150.0, 24.0, 0.33))


def ring():
    """The clay, and what's drawn on it with chalk."""
    parts = Parts()
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    floor.add_top(parts, -0.4, CLAY, 0.95)
    lines = [[(x, y, 0) for y in np.linspace(-48, 48, 9)] for x in (-45, 45)]
    turns = np.linspace(0, 2 * np.pi, 96, endpoint=False)
    rings = [np.stack([far * np.cos(turns), far * np.sin(turns), 0 * turns], -1) for far in (215, 375, 480, 585)]
    for path, closed in [(line, False) for line in lines] + [(line, True) for line in rings]:
        points, faces = tube(path, 5 if not closed else 4, 6, closed=closed)
        points = points * vec(1, 1, 0.25)
        parts.add((points, faces), CHALK, "root", skin=np.maximum(floor.how_far(points), 0.0), rough=0.95)
    return parts


def ring_edge():
    """The rope around it and the clay under that, and the clay where it breaks."""
    parts = Parts()
    floor.add_edge_bones(parts)
    shade = lambda points: CLAY + (CLAY_DARK - CLAY) * smooth(-points[:, 2], 1, 60)[:, None]
    side = [(-floor.RIM - 4, -0.5), (-50, 0), (-30, 0), (-4, 0), (4, -8), (10, -30), (20, -80), (32, -150), (46, -260)]
    floor.add_edge(parts, "rim", side, shade, around=144, rough=0.95)
    # The rope lies half in the clay, with its outside where wrestlers fall.
    around, about = 480, 10
    turns = np.linspace(0, 2 * np.pi, around, endpoint=False)
    bend = np.linspace(0, 2 * np.pi, about, endpoint=False)
    out = floor.HOME - 12 + np.outer(12 * np.cos(bend), np.ones(around))
    high = np.outer(9 * np.sin(bend) - 1.5, np.ones(around))
    points = np.stack([out * np.cos(turns), out * np.sin(turns), high], -1).reshape(-1, 3)
    faces = outward(points, sheet(about + 1, around, True) % (about * around))
    strands = (np.add.outer(bend / (2 * np.pi), 60 * turns / (2 * np.pi)) % 1.0 < 0.5).reshape(-1)
    parts.add((points, faces), np.where(strands[:, None], ROPE, ROPE_DARK), "rim", rough=0.9, shapes={"wide": floor.outward_by(points, floor.REACH)})

    rng = np.random.RandomState(6)
    broken = lambda points: np.where(points[:, 2:] > -3, CLAY * 1.12, (CLAY + (CLAY_DARK - CLAY) * smooth(-points[:, 2:], -10, 70)) * rng.uniform(0.78, 1.0, len(points))[:, None])
    floor.add_edge(parts, "wall", [(-7, -0.6), (0, -0.6), (2, -10), (0, -24), (5, -42), (4, -66), (12, -98), (16, -140), (24, -260)], broken, wave=floor.jag, crumbly=2.4, rough=0.95)
    return parts


# --- The hall -------------------------------------------------------------------------

CROWDS = 8


def place(thin):
    parts = Parts()
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    # People hop on these, a few on each, so the crowd never moves as one.
    for index in range(CROWDS):
        parts.bone(f"crowd_{index}", "root", (0, 0, 0), (0, 0, 15))
    add_room(parts)
    rng = np.random.RandomState(12)
    wardrobe = crowd.Wardrobe(thin)
    for far, high, light in ROWS:
        apart = np.degrees(166 / far)
        for around in np.arange(-92, 92, apart):
            turn = np.radians(90 - around + rng.uniform(-1, 1))
            # They're a bit dim, and everyone's a little smaller than a wrestler, so those stand out.
            ways = turn_about("z", np.degrees(turn) - 90 + rng.uniform(-9, 9)) * rng.uniform(0.84, 0.96)
            bone = f"crowd_{rng.randint(CROWDS)}"
            for points, faces, color, rough, normals in crowd.person(wardrobe, rng, far == ROWS[0][0]):
                parts.add((points @ ways.T + vec(far * np.cos(turn), far * np.sin(turn), high), faces), color * light, bone, rough=rough, normals=normals if normals is None else normals @ ways.T / np.linalg.norm(ways[0]))
    return parts


def add_room(parts):
    boards = lambda points: linear("#5b4c70") * (0.86 + 0.14 * (np.floor(np.hypot(points[:, 0], points[:, 1]) / 130) % 2))[:, None]
    spots = [(3600, GROUND)] + [(far, GROUND) for far in np.arange(1300, 0, -65.0)] + [(1, GROUND)]
    points, faces = turned(spots, 96)
    up = np.broadcast_to(vec(0, 0, 1), points.shape)
    a, b, c = points[faces[0]]
    parts.add((points, faces if np.cross(b - a, c - a)[2] > 0 else faces[:, ::-1]), boards(points), "root", rough=0.8, normals=up)
    # A soft mat all around the ring, for whoever comes flying.
    for low, high, color in ((520, 612, "#3f8494"), (616, 708, "#336f80")):
        mat = [(low, GROUND - 2), (high, GROUND - 2), (high + 5, GROUND + 6), (high - 2, GROUND + 14), (low + 2, GROUND + 14), (low - 5, GROUND + 6), (low, GROUND - 2)]
        points, faces = turned(mat, 128)
        parts.add((points, outward(points, faces)), linear(color), "root", rough=0.55)
    # The steps they stand on.
    for far, high, light in ROWS:
        step = [(far - 68, GROUND - 4), (far - 68, high - 6), (far - 62, high), (far + 90, high), (far + 90, GROUND - 4), (far - 68, GROUND - 4)]
        points, faces = turned(step, 96)
        parts.add((points, outward(points, faces)), linear("#77659a") * light, "root", rough=0.85)
    # A curtain in big folds behind them all.
    turns = np.radians(np.linspace(15, 165, 360))
    heights = np.array([GROUND, 150, 420, 700, 1000])
    folds = 1320 + 26 * np.sin(38 * turns)
    points = np.concatenate([np.stack([folds * np.cos(turns), folds * np.sin(turns), 0 * turns + high], -1) for high in heights])
    faces = sheet(len(heights), len(turns))
    a, b, c = points[faces[0]]
    faces = faces if np.cross(b - a, c - a) @ a < 0 else faces[:, ::-1]
    dim = (0.30 + 0.20 * np.sin(38 * np.arctan2(points[:, 1], points[:, 0]) + np.pi))[:, None] + 0.25 * smooth(points[:, 2], 200, 700)[:, None]
    slopes = np.gradient(folds, turns)
    normals = np.stack([-(folds * np.cos(turns) + slopes * np.sin(turns)), -(folds * np.sin(turns) - slopes * np.cos(turns)), 0 * turns], -1)
    normals = np.tile(normals / np.linalg.norm(normals, axis=1, keepdims=True), (len(heights), 1))
    parts.add((points, faces), linear("#c24a78") * dim, "root", rough=0.95, normals=normals)
    # Paper lanterns.
    for index, around in enumerate(np.linspace(-66, 66, 12)):
        turn = np.radians(90 - around)
        spot = vec(1190 * np.cos(turn), 1190 * np.sin(turn), 372 - 34 * np.cos(np.radians(90 * (index % 2))))
        points, faces = ball(spot, (52, 52, 60), 16)
        ribs = np.floor((points[:, 2] - spot[2]) / 12) % 2 == 0
        parts.add((points, faces), np.where(ribs[:, None], linear("#ffe3a3"), linear("#ffd27a")), "root", rough=0.7)
        for side in (-1, 1):
            points, faces = turned([(1, -6), (24, -6), (24, 6), (1, 6)], 20)
            parts.add((points + spot + vec(0, 0, 58 * side), faces), INK, "root", rough=0.7)


def bench():
    """Its top is at zero, where they stand. The legs go down into the ground."""
    parts = Parts()
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    wood, dark = linear("#d99a5b"), linear("#a86a3a")
    for y in (-34, 34):
        parts.add(skin(lambda points: box(points, (0, y, -9), (320, 30, 9), 5), (-328, y - 38, -26), (328, y + 38, 8), 8), wood, "root", rough=0.7)
    for x in (-250, 0, 250):
        parts.add(skin(lambda points: box(points, (x, 0, -110), (16, 50, 100), 6), (x - 24, -58, -218), (x + 24, 58, 0), 9), dark, "root", rough=0.7)
    return parts
