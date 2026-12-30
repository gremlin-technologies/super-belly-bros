"""A glass of milk with a cookie in it. The cookie is the ring, and breakfast came to watch."""
import numpy as np

from arena import floor
from shared.parts import Parts
from shared.shapes import ball, blend, box, egg, linear, onto, outward, overlap, sheet, skin, smooth, tube, turn_about, turned, vec

INK = linear("#1c1420")
COCOA = linear("#3a2622")
COCOA_LIGHT = linear("#5f4238")
CREAM = linear("#fff1d6")
MILK = linear("#ece2d2")

# In centimeters, for the ring of two players. The game makes all of it bigger for a bigger ring.
# SumoStage.cpp has the first two as well.
SURFACE = -90.0
GLASS = 800.0
RIM = 92.0
TABLE = -900.0


# --- The cookie -----------------------------------------------------------------------


def cookie():
    """Two wafers with cream between them. The pattern on it is ours: rows of round bellies."""
    parts = Parts()
    floor.add_bones(parts)
    scallops = lambda turns: 4.5 * np.cos(36 * turns)
    shade = lambda points: COCOA + (COCOA_LIGHT - COCOA) * (0.35 * smooth(-points[:, 2] % 53.0, 2.0, 12.0))[:, None]
    top = [(-55, 0), (-31, 0), (-28, -1.6), (-24, -1.6), (-21, 0), (-9, 0), (-3, -2), (0, -7), (0, -15), (-4, -21), (-14, -23)]
    floor.add_edge(parts, top, shade, wave=scallops, middle=True, rough=0.75)
    cream = [(-16, -22), (-8, -24), (-4, -30), (-4, -46), (-8, -52), (-16, -54)]
    floor.add_edge(parts, cream, CREAM, around=144, rough=0.5)
    bottom = [(-14, -53), (-4, -55), (0, -61), (0, -71), (-4, -77), (-14, -80), (-40, -80)]
    floor.add_edge(parts, bottom, shade, wave=scallops, rough=0.75)

    for band in range(floor.BANDS):
        far = floor.BAND * (band + 0.5)
        if band == 0:
            # The biggest belly is in the middle.
            floor.add_line(parts, 0, floor.circle(58), 3.4, COCOA_LIGHT, closed=True)
            floor.add_line(parts, 0, floor.circle(9, count=24), 3.4, COCOA_LIGHT, closed=True)
        elif band % 2:
            count = 6 * band + 4
            floor.add_line(parts, band, floor.circle(far, wave=9, waves=count, count=12 * count), 2.8, COCOA_LIGHT, closed=True)
        else:
            count = 9 * band
            for index in range(count):
                turn = 2 * np.pi * (index + 0.5) / count
                spot = far * np.cos(turn), far * np.sin(turn)
                floor.add_line(parts, band, floor.circle(19, spot, 24), 2.6, COCOA_LIGHT, closed=True)
                parts.add(ball((*spot, 0), (4.5, 4.5, 1.6), 10), COCOA_LIGHT, f"band_{band}", rough=0.8)
    return parts


def crumb():
    """What breaks off the edge, in a box of 100 each way. The game stretches it to size."""
    parts = Parts()
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    bumpy = lambda points, seed: 3.0 * np.sin(points[:, 1] / 7 + seed) * np.sin(points[:, 0] / 9 + 2 * seed)
    for middle, high, reach, color, seed in ((35, 15, 47, COCOA, 1), (0, 22, 42, CREAM, 2), (-35, 15, 47, COCOA, 3)):
        shape = lambda points: box(points, (0, 0, middle), (reach, reach, high), 7) + bumpy(points, seed)
        points, faces = skin(shape, (-56, -56, middle - 24), (56, 56, middle + 24), 8)
        parts.add((points, faces), color, "root", rough=0.75)
    return parts


# --- The glass ------------------------------------------------------------------------


def glass():
    """Only the glass itself. The game draws it see-through."""
    parts = Parts()
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    line = [(1, TABLE - 8), (GLASS - 30, TABLE - 8), (GLASS + 26, SURFACE), (GLASS + 26, RIM), (GLASS + 18, RIM + 10), (GLASS + 8, RIM + 10), (GLASS, RIM)]
    line += [(GLASS, SURFACE), (GLASS - 50, TABLE + 30), (1, TABLE + 30)]
    points, faces = turned(line, 128)
    parts.add((points, outward(points, faces)), linear("#cfe9f5"), "root", rough=0.1)
    # Where the light falls on it. `player` is how much less see-through a point is.
    for start, end, low, high in ((117, 113, 34, -18), (112.4, 111, 60, -40), (57, 53, 34, -22)):
        # A stroke with round ends that lies on the inside of the glass.
        along = np.linspace(0, 1, 17)
        wide = 1.5 * np.sqrt(1 - (2 * along - 1) ** 6) * (0.5 if abs(start - end) < 2 else 1.0)
        middle, up = start + (end - start) * along, SURFACE + low + (RIM + high - SURFACE - low) * along
        side = lambda lean: np.stack([(GLASS - 3) * np.cos(np.radians(middle + lean)), (GLASS - 3) * np.sin(np.radians(middle + lean)), up], -1)
        points, faces = np.concatenate([side(-wide), side(wide)]), sheet(2, 17)
        a, b, c = points[faces[8]]
        faces = faces if np.cross(b - a, c - a)[1] < 0 else faces[:, ::-1]
        parts.add((points, faces), linear("#ffffff"), "root", player=0.45, normals=-points * vec(1, 1, 0) / GLASS)
    return parts


def arc(radius, high, start, end, count=40):
    turns = np.radians(np.linspace(start, end, count))
    return np.stack([radius * np.cos(turns), radius * np.sin(turns), np.broadcast_to(high, count)], -1)


def place(thin):
    """The milk, the table under it all and everyone who holds on to the rim."""
    parts = Parts()
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    add_milk(parts)
    add_kitchen(parts)
    # The edge of the glass and the light on it, so everyone sees where it is.
    parts.add(tube(arc(GLASS + 13, RIM + 6, 0, 357, 128), 7, 8, closed=True), linear("#f2fbff"), "root", rough=0.2)
    add_fans(parts, thin)
    return parts


def add_milk(parts):
    rows = [(GLASS - 52, TABLE + 32), (GLASS - 1.5, SURFACE + 11), (GLASS - 14, SURFACE + 3)]
    rows += [(far, SURFACE) for far in np.linspace(GLASS - 34, 1, 26)]
    points, faces = turned(rows, 144)
    x, y = points[:, 0], points[:, 1]
    calm = points[:, 2] > SURFACE - 1
    points[:, 2] += calm * 2.6 * np.sin(x / 105 + 1.3 * np.sin(y / 180)) * np.cos(y / 120)
    # Bluer in the shade of the glass, and in the wave around the cookie.
    far = np.hypot(x, y)
    shade = np.maximum(smooth(far, GLASS - 190, GLASS), 0.55 * smooth(-np.abs(far - 0.66 * GLASS), -40, 0))[:, None]
    color = MILK * (1 - 0.6 * shade) + linear("#b9c6dc") * 0.6 * shade
    parts.add((points, outward(points, faces)), color, "root", rough=0.42)
    # A few bubbles where the milk meets the glass.
    rng = np.random.RandomState(4)
    for middle in (28, 75, 133, 160, 205, 250, 310):
        for _ in range(7):
            turn, size = np.radians(middle + rng.normal() * 3.4), rng.uniform(8, 24)
            far = GLASS - size - rng.uniform(2, 34)
            parts.add(ball((far * np.cos(turn), far * np.sin(turn), SURFACE + 1), (size, size, 0.62 * size), 14), linear("#fffdf8"), "root", rough=0.3)


def add_kitchen(parts):
    """A checkered tablecloth, and a wall far behind."""
    size, count = 260.0, 20
    dark, both, light = linear("#8580cc"), linear("#a19bdc"), linear("#bfbaeb")
    points, faces, colors = [], [], []
    for column in range(-count, count):
        for row in range(-count, count):
            start = len(points)
            points += [(size * (column + a), size * (row + b), TABLE - 10) for a, b in ((0, 0), (1, 0), (1, 1), (0, 1))]
            faces += [(start, start + 1, start + 2), (start, start + 2, start + 3)]
            colors += [(dark, both, light)[column % 2 + row % 2]] * 4
    up = np.broadcast_to(vec(0, 0, 1), (len(points), 3))
    parts.add((np.array(points), np.array(faces)), np.array(colors), "root", rough=0.95, normals=up)
    # Only behind the glass, where a camera can look.
    turns = np.radians(np.linspace(-10, 190, 60))
    heights = np.linspace(TABLE - 400, 3200, 12)
    wall = np.concatenate([np.stack([5000 * np.cos(turns), 5000 * np.sin(turns), 0 * turns + high], -1) for high in heights])
    faces = sheet(len(heights), len(turns))
    a, b, c = wall[faces[len(turns)]]
    faces = faces if np.cross(b - a, c - a) @ a < 0 else faces[:, ::-1]
    fade = smooth(wall[:, 2], TABLE, 2200)[:, None]
    parts.add((wall, faces), linear("#74bfcb") * (1 - fade) + linear("#c4e9ec") * fade, "root", rough=1.0, normals=-wall * vec(1, 1, 0) / 5000)


# --- Who watches ----------------------------------------------------------------------


class Fan:
    """Someone who looks along -Y. `place` puts them at the rim on a bone of their own."""

    def __init__(self):
        self.pieces = []

    def add(self, mesh, color, rough=0.5):
        points, faces = mesh
        self.pieces.append((points, faces, np.broadcast_to(color, points.shape), rough))

    def eyes(self, spot, size, apart):
        for side in (-1, 1):
            middle = vec(*spot) + vec(side * apart / 2, 0, 0)
            radii = vec(size, 0.8 * size, 1.08 * size)
            self.add(ball(middle, radii, 20), linear("#f7f5f2"), 0.15)
            way = vec(-0.05 * side, -1, -0.24)
            pupil = middle + way / np.linalg.norm(way) * radii * 0.7
            self.add(ball(pupil, (0.47 * size, 0.3 * size, 0.5 * size), 16), linear("#17131a"), 0.15)
            self.add(ball(pupil + vec(-0.17, -0.3, 0.2) * size, 0.13 * size, 8), linear("#ffffff"), 0.1)

    def grin(self, spot, wide, high, lean=0.0):
        """An open mouth: a flat half moon in ink, with the inside, the teeth and a tongue in front."""
        turn = turn_about("x", lean)
        half = np.linspace(np.pi, 2 * np.pi, 20)
        moon = lambda more: np.stack([(wide / 2 + more) * np.cos(half), (high + more) * np.sin(half) + 0.4 * more], -1)
        tongue = np.linspace(0, 2 * np.pi, 18, endpoint=False)
        layers = [
            (moon(0.06 * wide), INK),
            (moon(0), linear("#7a1f2e")),
            (vec(0, -0.68 * high) + np.stack([0.19 * wide * np.cos(tongue), 0.24 * high * np.sin(tongue)], -1), linear("#f0657a")),
            (vec((-0.42 * wide, 0), (-0.38 * wide, -0.24 * high), (0.38 * wide, -0.24 * high), (0.42 * wide, 0)), linear("#ffffff")),
        ]
        for depth, (outline, color) in enumerate(layers):
            self.add(slab(outline, 1.2 * depth, turn, spot), color, 0.6)


def slab(outline, front, turn=np.eye(3), spot=(0, 0, 0), thick=7.0):
    """A flat cutout that faces -Y. The outline has no dents."""
    count = len(outline)
    area = np.sum(outline[:, 0] * np.roll(outline[:, 1], -1) - np.roll(outline[:, 0], -1) * outline[:, 1])
    outline = outline if area > 0 else outline[::-1]
    near = np.stack([outline[:, 0], np.full(count, -front), outline[:, 1]], -1)
    around = np.arange(count)
    after = (around + 1) % count
    fan = np.stack([0 * around, around, after], -1)[1:-1]
    sides = np.concatenate([np.stack([around, around + count, after + count], -1), np.stack([around, after + count, after], -1)])
    # The front has points of its own, so its edge stays sharp.
    points = np.concatenate([near, near, near + vec(0, thick, 0)])
    return points @ turn.T + vec(*spot), np.concatenate([fan, sides + count])


def flat_egg(points, middle, radii):
    return egg(points * vec(1, 0, 1), (middle[0], 0, middle[1]), (radii[0], 60, radii[1]))


def toast():
    fan = Fan()

    def slice_(points):
        crown = blend(flat_egg(points, (-62, 330), (85, 62)), flat_egg(points, (62, 330), (85, 62)), 30)
        return blend(crown, box(points * vec(1, 0, 1), (0, 0, 185), (118, 80, 150), 26), 24)

    shape = lambda points: overlap(slice_(points), np.abs(points[:, 1]) - 26, 16)
    points, faces = skin(shape, (-165, -40, 20), (165, 40, 410), 9)
    crust = smooth(slice_(points), -24, -14)[:, None]
    fan.add((points, faces), linear("#f9dfa6") * (1 - crust) + linear("#b46a2c") * crust, 0.85)
    # Butter for hair.
    for middle, radii in (((20, -24, 352), (74, 16, 30)), ((62, -24, 318), (18, 13, 34)), ((-30, -24, 330), (16, 12, 24))):
        fan.add(ball(middle, radii, 18), linear("#ffe169"), 0.3)
    fan.eyes((0, -30, 262), 30, 72)
    fan.grin((0, -32, 205), 92, 46)
    return fan, linear("#e6b878")


def soft_egg():
    fan = Fan()
    white = linear("#f7dcc0")
    fan.add(skin(lambda points: egg(points, (0, 0, 290), (104, 104, 150)), (-125, -125, 130), (125, 125, 460), 12), white, 0.55)
    # The top of the shell is a hat, cracked all around.
    crack = lambda points: 367 + 20 * np.abs((np.arctan2(points[:, 1], points[:, 0]) * 9 / np.pi) % 2 - 1)
    shell = lambda points: np.maximum(egg(points, (0, 0, 293), (112, 112, 156)), crack(points) - points[:, 2])
    fan.add(skin(shell, (-125, -125, 340), (125, 125, 470), 8), linear("#fff8ee"), 0.6)
    cup, faces = turned([(1, 60), (60, 95), (108, 150), (116, 215), (110, 218), (100, 200), (1, 190)], 40)
    fan.add((cup, outward(cup, faces)), linear("#ff8a6b"), 0.35)
    fan.eyes((0, -96, 318), 25, 58)
    fan.grin((0, -104, 272), 66, 30, -6)
    for side in (-1, 1):
        fan.add(ball((62 * side, -86, 285), (15, 6, 10), 12), linear("#f7a88f"), 0.7)
    return fan, white


def strawberry():
    fan = Fan()
    red = linear("#f0476a")
    shape = lambda points: blend(egg(points, (0, 0, 205), (118, 108, 95)), egg(points, (0, 0, 110), (66, 62, 110)), 70)
    fan.add(skin(shape, (-140, -130, -20), (140, 130, 320), 11), red, 0.35)
    rng = np.random.RandomState(4)
    seeds = []
    for _ in range(700):
        turn, high = rng.uniform(0, 2 * np.pi), rng.uniform(20, 260)
        way = vec(np.cos(turn), np.sin(turn), 0)
        if way[1] < -0.55 and 120 < high < 250 and abs(way[0]) < 0.7:
            continue
        spot = onto(shape, (100 * way + vec(0, 0, high))[None], 12)[0]
        if len(seeds) < 44 and all(np.linalg.norm(spot - seed) > 38 for seed in seeds):
            seeds.append(spot)
            fan.add(ball(spot, (4.5, 4.5, 7), 8), linear("#ffe08a"))
    for index in range(9):
        lean = turn_about("z", 40 * index) @ turn_about("y", 14 + 6 * (index % 2))
        leaf = ball((52, 0, 0), (62, 19, 5), 14)
        fan.add((leaf[0] @ lean.T + vec(0, 0, 296), leaf[1]), linear("#4fae5c"), 0.6)
    fan.add(tube([(0, 0, 290), (4, 0, 330), (18, 0, 352)], (9, 8, 10), 10), linear("#4fae5c"), 0.6)
    fan.eyes((0, -104, 222), 29, 66)
    fan.grin((0, -101, 168), 70, 36, 12)
    return fan, red


def banana():
    fan = Fan()
    yellow = linear("#ffd44d")
    turns = np.linspace(-0.95, 0.9, 26)
    path = np.stack([-250 + 290 * np.cos(turns), 0 * turns, 250 + 300 * np.sin(turns)], -1)
    points, faces = tube(path, np.interp(turns, [-0.95, -0.7, 0, 0.65, 0.8, 0.9], [24, 56, 70, 52, 22, 17]), 20)
    tips = ((points[:, 2] > 475) | (points[:, 2] < 8))[:, None]
    fan.add((points, faces), np.where(tips, linear("#7a5a2a"), yellow))
    fan.eyes((38, -66, 330), 26, 58)
    across = np.linspace(-1, 1, 13)
    fan.add(tube(np.stack([36 + 32 * across, 0 * across - 74, 284 - 18 * (1 - across**2)], -1), 5, 8), INK, 0.6)
    return fan, yellow


def muffin():
    fan = Fan()
    brown = linear("#c98645")
    rows = [(1, 0), (96, 0), (134, 170), (130, 176), (1, 176)]
    points, faces = turned(rows, 120, lambda turns: 0.0 * turns)
    pleats = 1 + 0.05 * np.cos(24 * np.arctan2(points[:, 1], points[:, 0]))
    points = points * np.stack([pleats, pleats, np.ones(len(points))], -1)
    fan.add((points, outward(points, faces)), np.where((pleats > 1)[:, None], linear("#e9f6ff"), linear("#8fd0ee")), 0.7)
    shape = lambda points: blend(egg(points, (0, 0, 205), (168, 168, 84)), egg(points, (20, 0, 260), (104, 104, 66)), 50)
    fan.add(skin(shape, (-190, -190, 110), (190, 190, 345), 12), brown, 0.85)
    rng = np.random.RandomState(8)
    for _ in range(26):
        turn, far = rng.uniform(0, 2 * np.pi), rng.uniform(20, 150)
        spot = onto(shape, vec((far * np.cos(turn), far * np.sin(turn), 300)), 14)[0]
        if spot[1] > -60 or abs(spot[0]) > 90:
            fan.add(ball(spot, (13, 13, 11), 10), linear("#4a4fa8"), 0.35)
    fan.eyes((0, -150, 232), 29, 70)
    fan.grin((0, -166, 186), 84, 34, 8)
    return fan, brown


# Who, how far around the rim in degrees, how high, how big, and how much they lean.
FANS = (
    (banana, -52, -186, 0.95, 7),
    (soft_egg, -33, -166, 0.98, 5),
    (toast, -13, -110, 1.0, -2),
    (muffin, 9, -72, 0.98, -5),
    (strawberry, 31, -84, 1.05, -7),
    (soft_egg, 52, -166, 0.95, -9),
)


def add_fans(parts, thin):
    for index, (make, around, high, size, lean) in enumerate(FANS):
        fan, hands = make()
        turn = np.radians(90 - around)
        far = GLASS + 175
        spot = vec(far * np.cos(turn), far * np.sin(turn), high)
        ways = turn_about("z", -0.85 * around) @ turn_about("y", lean)
        bone = f"fan_{index}"
        parts.bone(bone, "root", spot, (0, 0, 15))
        for points, faces, color, rough in fan.pieces:
            if len(faces) > 6000:
                # Fewer triangles, and each point takes the color of what was there before.
                fewer, faces = thin(points, faces, 5000)
                nearest = np.concatenate([np.argmin(((some[:, None] - points[None]) ** 2).sum(-1), 1) for some in np.array_split(fewer, 40)])
                points, color = fewer, color[nearest]
            parts.add((points * size @ ways.T + spot, faces), color, bone, rough=rough)
        # Hands on the rim, to pull themselves up.
        for side in (-1, 1):
            grip = turn + 0.115 * side
            on_rim = lambda angle, far, up: (far * np.cos(angle), far * np.sin(angle), up)
            parts.add(ball(on_rim(grip, GLASS + 8, RIM + 18), (23, 23, 16), 14), hands, "root")
            for finger in (-1, 0, 1):
                angle = grip + 0.018 * finger
                points, faces = ball((0, 0, 0), (8, 16, 10), 10)
                points = points @ turn_about("z", np.degrees(angle) - 90).T + vec(*on_rim(angle, GLASS - 11, RIM + 11))
                parts.add((points, faces), hands, "root")
        # Everyone stands on a pile of plates, or they'd never get up here.
        rows = [(1, TABLE - 8)]
        for plate in range(int((high - 20 * (make is not banana) - TABLE) / 62)):
            low = TABLE - 8 + 62 * plate
            rows += [(70, low), (150, low + 40), (150, low + 50), (70, low + 62)]
        points, faces = turned(rows + [(1, rows[-1][1])], 28)
        parts.add((points + vec(1.09 * spot[0], 1.09 * spot[1], 0), outward(points, faces)), linear("#f4ecdf"), "root", rough=0.3)


def wafer():
    """The bench: its top is at zero, where they stand."""
    parts = Parts()
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    points, faces = skin(lambda points: box(points, (0, 0, -17), (320, 65, 17), 7), (-330, -75, -42), (330, 75, 8), 7)
    x, y, z = points.T
    grid = ((np.abs((x + y) % 54 - 27) < 5) | (np.abs((x - y) % 54 - 27) < 5)) & (z > -4)
    color = np.where(grid[:, None], linear("#d9688a"), linear("#f59ab5"))
    parts.add((points, faces), np.where(((z < -10) & (z > -24))[:, None], linear("#ffd9e4"), color), "root", rough=0.85)
    return parts


DROPS = 9


def splash():
    """A crown of milk, drops that fly off and a wave that runs away. The game moves the bones."""
    parts = Parts()
    parts.bone("root", None, (0, 0, 0), (0, 0, 15))
    for name in ("crown", "wave"):
        parts.bone(name, "root", (0, 0, 0), (0, 0, 15))
    count, around = 11, 176
    turns = np.linspace(0, 2 * np.pi, around, endpoint=False)
    peaks = (0.5 + 0.5 * np.cos(count * turns)) ** 1.4
    high = 34 + 50 * peaks * (1 + 0.3 * np.sin(3 * turns + 1))
    rows = ((0, 88), (0.3, 94), (0.65, 108), (1, 130), (1.03, 126), (0.98, 119), (0.6, 95), (0.25, 81), (0, 72))
    points = np.concatenate([np.stack([far * np.cos(turns), far * np.sin(turns), up * high - 5 * (up == 0)], -1) for up, far in rows])
    faces = sheet(len(rows), around, True)
    a, b, c = (points[faces[:, i]] for i in range(3))
    outside = np.arange(len(faces)) < 2 * around
    faces = faces if np.einsum("ij,ij->", (a * vec(1, 1, 0))[outside], np.cross(b - a, c - a)[outside]) > 0 else faces[:, ::-1]
    parts.add((points, faces), MILK, "crown", rough=0.4)
    for index in range(count):
        turn = 2 * np.pi * index / count
        up = 34 + 50 * (1 + 0.3 * np.sin(3 * turn + 1))
        parts.add(ball((134 * np.cos(turn), 134 * np.sin(turn), up + 4), 13, 12), MILK, "crown", rough=0.4)
    parts.add(tube(floor.circle(150, count=72), 7, 8, closed=True), linear("#ffffff"), "wave", rough=0.4)
    rng = np.random.RandomState(3)
    for index in range(DROPS):
        parts.bone(f"drop_{index}", "root", (0, 0, 0), (0, 0, 15))
        parts.add(ball((0, 0, 0), rng.uniform(9, 19), 12), MILK, f"drop_{index}", rough=0.4)
    return parts
