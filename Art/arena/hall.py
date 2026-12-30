"""A plain ring of clay with a rope around it, in a hall full of people."""
import numpy as np

from arena import floor
from arena.milk import slab
from shared.parts import Parts
from shared.shapes import ball, box, egg, linear, outward, sheet, skin, smooth, tube, turn_about, turned, vec

INK = linear("#1c1420")
CLAY = linear("#d9a06b")
CLAY_DARK = linear("#a8683f")
CHALK = linear("#fff4e2")
ROPE, ROPE_DARK = linear("#f3d79a"), linear("#c08a3e")

# In centimeters, for the ring of two players. SumoStage.cpp has the first one as well.
GROUND = -140.0
# How far out each row of seats is, how high its floor, and how bright it is there.
ROWS = ((850.0, -128.0, 0.62), (1000.0, -52.0, 0.48), (1150.0, 24.0, 0.36))


def ring():
    parts = Parts()
    floor.add_bones(parts)
    shade = lambda points: CLAY + (CLAY_DARK - CLAY) * smooth(-points[:, 2], 1, 60)[:, None]
    side = [(-55, 0), (-30, 0), (-4, 0), (4, -8), (10, -30), (20, -80), (32, -150), (46, -260)]
    floor.add_edge(parts, side, shade, around=144, middle=True, rough=0.95)
    # The rope lies half in the clay, with its outside where wrestlers fall.
    around, about = 480, 10
    turns = np.linspace(0, 2 * np.pi, around, endpoint=False)
    bend = np.linspace(0, 2 * np.pi, about, endpoint=False)
    out = floor.HOME - 12 + np.outer(12 * np.cos(bend), np.ones(around))
    high = np.outer(9 * np.sin(bend) - 1.5, np.ones(around))
    points = np.stack([out * np.cos(turns), out * np.sin(turns), high], -1).reshape(-1, 3)
    faces = sheet(about + 1, around, True) % (about * around)
    strands = (np.add.outer(bend / (2 * np.pi), 60 * turns / (2 * np.pi)) % 1.0 < 0.5).reshape(-1)
    points, faces = points, outward(points, faces)
    parts.add((points, faces), np.where(strands[:, None], ROPE, ROPE_DARK), "root", rough=0.9, shapes={"wide": floor.outward_by(points, floor.REACH)})

    for x in (-45, 45):
        floor.add_line(parts, 0, [(x, y, 0) for y in np.linspace(-48, 48, 9)], 5, CHALK, flat=0.25, rough=0.95)
    for band in (2, 4, 6):
        floor.add_line(parts, band, floor.circle(floor.BAND * (band + 0.5), wave=1.6, waves=7), 4, CHALK, closed=True, flat=0.25, rough=0.95)
    return parts


def lump():
    """What breaks off the edge, in a box of 100 each way. The game stretches it to size."""
    parts = Parts()
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    shape = lambda points: box(points, (0, 0, 0), (47, 47, 47), 9) + 3.5 * np.sin(points[:, 1] / 9) * np.sin(points[:, 0] / 8 + 1) + 2 * np.sin(points[:, 2] / 7)
    points, faces = skin(shape, (-58, -58, -58), (58, 58, 58), 9)
    shade = smooth(-points[:, 2], -40, 30)[:, None]
    parts.add((points, faces), CLAY * (1 - shade) + CLAY_DARK * shade, "root", rough=0.95)
    points, faces = tube([(30, y, 46) for y in np.linspace(-44, 44, 23)], 15, 10)
    twist = np.floor((points[:, 1] + 0.6 * points[:, 0]) / 11) % 2 == 0
    parts.add((points, faces), np.where(twist[:, None], ROPE, ROPE_DARK), "root", rough=0.9)
    return parts


# --- The hall -------------------------------------------------------------------------

CROWDS = 8
SHIRTS = ("#7f72a6", "#6685a8", "#a37089", "#66999a", "#a98a72", "#8b80b8", "#7894b0", "#ac8088")


def place():
    parts = Parts()
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    # People hop on these, a few on each, so the crowd never moves as one.
    for crowd in range(CROWDS):
        parts.bone(f"crowd_{crowd}", "root", (0, 0, 0), (0, 0, 15))
    add_room(parts)
    rng = np.random.RandomState(12)
    count = 0
    for far, high, light in ROWS:
        apart = np.degrees(128 / far)
        for around in np.arange(-104, 104, apart):
            turn = np.radians(90 - around + rng.uniform(-1, 1))
            add_person(parts, rng, count, vec(far * np.cos(turn), far * np.sin(turn), high), turn, light)
            count += 1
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
        points, faces = ball(spot, (52, 52, 60), 24)
        ribs = np.floor((points[:, 2] - spot[2]) / 12) % 2 == 0
        parts.add((points, faces), np.where(ribs[:, None], linear("#ffe3a3"), linear("#ffd27a")), "root", rough=0.7)
        for side in (-1, 1):
            points, faces = turned([(1, -6), (24, -6), (24, 6), (1, 6)], 20)
            parts.add((points + spot + vec(0, 0, 58 * side), faces), INK, "root", rough=0.7)


def add_person(parts, rng, index, spot, turn, light):
    """A round body with a face. They're simple and a bit dim, so the wrestlers stand out."""
    size = rng.uniform(0.86, 1.12)
    wide = rng.uniform(46, 58)
    high = rng.uniform(140, 185)
    shirt = linear(SHIRTS[rng.randint(len(SHIRTS))])
    face = turn_about("z", np.degrees(turn) - 90 + rng.uniform(-9, 9))
    bone = f"crowd_{rng.randint(CROWDS)}"

    def add(mesh, color, rough=0.8):
        points, faces = mesh
        parts.add((points * size @ face.T + spot, faces), color * light, bone, rough=rough)

    # An egg, thicker at the bottom.
    points, faces = ball((0, 0, 0), 1.0, 16)
    points = points * vec(wide, wide * 0.9, high / 2) * np.stack([1 - 0.16 * points[:, 2]] * 2 + [np.ones(len(points))], -1) + vec(0, 0, high / 2 - 6)
    add((points, faces), shirt)
    eyes = 0.70 * high

    def front(up):
        share = (up - high / 2 + 6) / (high / 2)
        return -0.9 * wide * (1 - 0.16 * share) * np.sqrt(1 - share**2)

    for side in (-1, 1):
        add(ball((15 * side, front(eyes) + 1, eyes), (12, 8, 13), 10), linear("#fbf8f2"), 0.4)
        add(ball((14 * side, front(eyes) - 5.5, eyes - 1), (5.5, 4, 6), 8), INK, 0.4)
    if index % 3 == 0:
        ring_ = np.linspace(0, 2 * np.pi, 12, endpoint=False)
        add(slab(np.stack([9 * np.cos(ring_), 11 * np.sin(ring_)], -1), 0, spot=(0, front(eyes - 30) - 3, eyes - 30), thick=12), linear("#7a2a3c"))
    else:
        across = np.linspace(-1, 1, 7)
        add(tube(np.stack([15 * across, front(eyes - 30) - 1 + 2 * across**2, eyes - 23 - 9 * (1 - across**2)], -1), 3.2, 6), INK)
    if index % 2 == 0:
        # Hands up.
        for side in (-1, 1):
            reach = rng.uniform(0.8, 1.15)
            add(tube([(side * 0.86 * wide, 0, 0.46 * high), (side * (wide + 18), -6, 0.62 * high), (side * (wide + 14), -10, high * reach)], (11, 10, 13), 8), shirt * 0.9)
    if index % 5 == 1:
        points, faces = turned([(1, 0), (30, 0), (30, 7), (17, 9), (15, 34), (1, 35)], 16)
        add((points + vec(0, 0, high - 14), faces), linear("#e9d9b8"))
    elif index % 5 == 3:
        add(ball((0, 0, high - 2), (13, 13, 15), 10), linear("#3a2b3f"))
        add(ball((0, 4, high - 22), (0.62 * wide, 0.6 * wide, 20), 12), linear("#3a2b3f"))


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
