"""Draws everything flat that the game puts on the screen: the letters, the little bursts, the score,
the clock and the paper they lie on. All of it looks like ink and marker, as the hit words do.

    pip install -r Art/screen/requirements.txt
    python3 Art/screen/draw_screen.py           # writes Game/Content/Screen
    python3 Art/screen/draw_screen.py --check   # says whether those files are up to date

The files are in the repo, because a build has no other step that could make them.
"""
import argparse
import pathlib
import sys
import tempfile

import numpy as np
from PIL import Image, ImageChops, ImageDraw
from shapely import LineString, Polygon

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
OUT = HERE.parents[1] / "Game" / "Content" / "Screen"

from screen.letters import build_font  # noqa: E402

INK = "#1c1420"
PAPER = "#fffaf0"
GOLD = "#ffd23f"
RED = "#e8332a"
# Twice the size on a picture 1080 high, so it is sharp on a 4K screen too.
SCALE = 2
# Drawn this much bigger and then made smaller, for smooth edges.
FINE = 4


class Paper:
    """A picture this big on a screen 1080 high. Zero is in the middle and up is up, like the hit words."""

    def __init__(self, wide, tall):
        self.size = np.array([wide, tall], float)
        self.scale = SCALE * FINE
        self.image = Image.new("RGBA", tuple((self.size * self.scale).round().astype(int)), (28, 20, 32, 0))

    def spots(self, points):
        points = np.asarray(points, float) * np.array([1, -1]) + self.size / 2
        return [tuple(point) for point in points * self.scale]

    def layer(self, draw, color, alpha=1.0):
        mask = Image.new("L", self.image.size, 0)
        draw(ImageDraw.Draw(mask))
        if alpha < 1.0:
            mask = mask.point(lambda value: round(value * alpha))
        top = Image.new("RGBA", self.image.size, color)
        top.putalpha(mask)
        self.image.alpha_composite(top)

    def blob(self, outline, color, alpha=1.0):
        self.layer(lambda pen: pen.polygon(self.spots(outline), fill=255), color, alpha)

    def cut(self, outline):
        """Takes away what lies inside, so the game shows through."""
        mask = Image.new("L", self.image.size, 255)
        ImageDraw.Draw(mask).polygon(self.spots(outline), fill=0)
        self.image.putalpha(ImageChops.multiply(self.image.getchannel("A"), mask))

    def lines(self, lines, width, color, alpha=1.0):
        def draw(pen):
            half = width * self.scale / 2
            for line in lines:
                spots = self.spots(line)
                pen.line(spots, fill=255, width=round(2 * half), joint="curve")
                for x, y in spots:
                    pen.ellipse((x - half, y - half, x + half, y + half), fill=255)
        self.layer(draw, color, alpha)

    def save(self, name):
        size = tuple((self.size * SCALE).round().astype(int))
        # Colors keep their weight at soft edges, or a dark rim would show.
        self.image.convert("RGBa").resize(size, Image.LANCZOS).convert("RGBA").save(OUT_NOW / f"{name}.png", optimize=True)


def grown(shape, by):
    """The same outline this much further out, or in. Points stay sharp."""
    wider = Polygon(shape).buffer(by, join_style="mitre", mitre_limit=2.4)
    wider = max(getattr(wider, "geoms", [wider]), key=lambda piece: piece.area)
    return np.array(wider.exterior.coords[:-1])


def hatching(shape, apart, until=0.0):
    """Slanted marker lines in the lower right of a shape, where a hand would leave them."""
    inside = Polygon(shape)
    wide, tall = np.abs(shape).max(0)
    lines = []
    for start in np.arange(until, wide + tall, apart):
        # How far down and to the right of the middle this line runs.
        middle = np.array([start, -start * 0.55])
        cut = inside.intersection(LineString([middle - 2 * wide * np.array([0.6, 0.8]), middle + 2 * wide * np.array([0.6, 0.8])]))
        for piece in getattr(cut, "geoms", [cut]):
            spots = np.array(piece.coords)
            low = spots[spots[:, 1].argsort()]
            if len(low) == 2 and low[1, 1] - low[0, 1] > apart:
                # Only the lower part, and a little shorter each time.
                share = 0.62 - 0.16 * (len(lines) % 2)
                lines.append(np.array([low[0], low[0] + share * (low[1] - low[0])]))
    return lines


def burst(points, seed, half, out, inward=0.0):
    """The star behind WHAM: an oval with points that stand out from it."""
    rng = np.random.RandomState(seed)
    turns = np.linspace(0, 2 * np.pi, 2 * points, endpoint=False) + 0.1
    far = np.where(np.arange(2 * points) % 2 == 0, out * (0.65 + 0.35 * rng.rand(2 * points)), out * (0.06 + 0.08 * rng.rand(2 * points)) - inward)
    around = np.stack([np.cos(turns), np.sin(turns)], -1)
    return around * np.asarray(half, float) + around * far[:, None]


def round_shape(half, wobble=0.0, seed=0, count=120):
    """A circle or an oval, drawn by hand."""
    rng = np.random.RandomState(seed)
    turns = np.linspace(0, 2 * np.pi, count, endpoint=False)
    far = 1 + wobble * (np.sin(2 * turns + 6 * rng.rand()) + 0.6 * np.sin(3 * turns + 6 * rng.rand()))
    return np.stack([np.cos(turns), np.sin(turns)], -1) * np.asarray(half, float) * far[:, None]


def draw_bursts():
    """One for each perfect block, dodge or bump: still to earn, earned, and while a mega belly lasts."""
    shape = burst(9, 5, (15.0, 14.5), 12.0, inward=0.6)
    for name, edge, fill, heart in (("BurstFull", RED, GOLD, PAPER), ("BurstMega", "#7a2fd0", "#ff5fa8", GOLD)):
        paper = Paper(64, 64)
        paper.blob(grown(shape, 2.4) + np.array([1.3, -1.7]), INK)
        paper.blob(grown(shape, 2.4), INK)
        paper.blob(shape, edge)
        paper.blob(shape * 0.72, fill)
        paper.lines(hatching(shape * 0.66, 3.4, 2.0), 1.0, dim(fill, 0.8))
        paper.blob(shape * 0.36, heart)
        paper.save(name)
    paper = Paper(64, 64)
    paper.blob(grown(shape, 2.4), INK, 0.9)
    paper.cut(shape)
    paper.blob(grown(shape, 0.3), PAPER, 0.42)
    paper.save("BurstEmpty")


def dim(color, share):
    values = [int(color[i:i + 2], 16) for i in (1, 3, 5)]
    return "#" + "".join(f"{round(value * share):02x}" for value in values)


def draw_bellies():
    """The score: a golden belly with a button for each round won, and an empty one for each still to win."""
    shape = round_shape((18.5, 17.5), 0.012, 3)
    paper = Paper(56, 56)
    paper.blob(shape * 1.17 + np.array([1.4, -1.8]), INK)
    paper.blob(shape * 1.15, INK)
    paper.blob(shape * 0.97, "#f2a51f")
    paper.blob(shape * 0.86 + np.array([-1.2, 1.4]), GOLD)
    paper.lines([np.array([(-10.5, 6.5), (-7.2, 10.3), (-2.6, 12.2)])], 2.6, PAPER)
    # The belly button.
    paper.lines([np.array([(-2.6, 0.8), (0.4, -1.6), (3.4, 0.9)])], 2.6, INK)
    paper.lines([np.array([(0.4, -1.6), (0.5, -4.4)])], 2.6, INK)
    paper.save("BellyFull")
    paper = Paper(56, 56)
    paper.blob(shape * 1.15, INK, 0.9)
    paper.cut(shape * 0.97)
    paper.blob(shape * 0.98, PAPER, 0.42)
    paper.save("BellyEmpty")


def draw_clocks():
    """An alarm clock with an empty face for the seconds. The red one is for when the edge is about to fall."""
    for name, shell in (("Clock", "#79c7f7"), ("ClockHot", "#ff6a4d")):
        paper = Paper(150, 140)
        body = round_shape((56, 47), 0.008, 7) + np.array([0, -8])
        for side in (-1, 1):
            foot = np.array([(side * 32, -46), (side * 40, -61)])
            paper.lines([foot], 13, INK)
            paper.lines([foot], 6, shell)
            bell = round_shape((17, 13.5), 0.01, 2)
            lean = np.radians(-38 * side)
            bell = bell @ np.array([[np.cos(lean), -np.sin(lean)], [np.sin(lean), np.cos(lean)]]).T + np.array([side * 36, 41])
            paper.blob((bell - bell.mean(0)) * 1.24 + bell.mean(0), INK)
            paper.blob(bell, GOLD)
        paper.lines([np.array([(0, 38), (0, 54)])], 9, INK)
        paper.blob(round_shape((9, 6)) + np.array([0, 55]), INK)
        paper.blob(body * 1.0 + np.array([2, -3]), INK)
        middle = np.array([0, -8])
        paper.blob((body - middle) * 1.06 + middle, INK)
        paper.blob((body - middle) * 0.97 + middle, shell)
        paper.blob((body - middle) * 0.82 + middle, INK)
        paper.blob((body - middle) * 0.76 + middle, PAPER)
        paper.save(name)


def draw_marks():
    """What lies on the paper cards. The cards themselves are plain boxes that the game draws."""
    # What a marker leaves behind the line that is chosen.
    paper = Paper(240, 48)
    top = np.stack([np.linspace(-112, 112, 40), 17 + 1.6 * np.sin(np.linspace(0, 9, 40))], -1)
    low = np.stack([np.linspace(114, -110, 40), -17 + 1.4 * np.sin(np.linspace(1, 8, 40))], -1)
    paper.blob(np.concatenate([top, low]), GOLD)
    paper.lines([np.array([(-104, -8), (96, -10)]), np.array([(-90, 7), (108, 6)])], 2.2, "#f7bd22")
    paper.save("Marker")
    # A blot in white, which the game dyes.
    paper = Paper(64, 32)
    blot = round_shape((26, 11), 0.03, 9)
    paper.blob(blot * np.array([1.12, 1.27]), INK)
    paper.blob(blot, "#ffffff")
    paper.save("Blot")


def draw_title():
    """Behind the name of the game."""
    paper = Paper(1310, 490)
    shape = burst(21, 14, (500, 118), 92)
    paper.blob(grown(shape, 17) + np.array([9, -11]), INK)
    paper.blob(grown(shape, 17), INK)
    paper.blob(grown(shape, 9), RED)
    paper.blob(grown(shape, -9), INK)
    paper.blob(grown(shape, -15), GOLD)
    paper.lines(hatching(grown(shape, -26), 30, 210), 5, dim(GOLD, 0.87))
    paper.save("Title")


def draw_all():
    build_font(OUT_NOW / "Ink.ttf")
    draw_bursts()
    draw_bellies()
    draw_clocks()
    draw_marks()
    draw_title()


OUT_NOW = OUT


def main():
    global OUT_NOW
    parser = argparse.ArgumentParser(description="Draws what the game puts on the screen.")
    parser.add_argument("--check", action="store_true", help="only say whether the files are up to date")
    if not parser.parse_args().check:
        OUT.mkdir(parents=True, exist_ok=True)
        draw_all()
        print(f"{len(list(OUT.iterdir()))} files in {OUT}")
        return 0
    with tempfile.TemporaryDirectory() as folder:
        OUT_NOW = pathlib.Path(folder)
        draw_all()
        old = {path.name: path.read_bytes() for path in OUT.iterdir()}
        new = {path.name: path.read_bytes() for path in OUT_NOW.iterdir()}
    wrong = sorted(name for name in old.keys() | new.keys() if old.get(name) != new.get(name))
    print("Up to date." if not wrong else "Draw these again: " + ", ".join(wrong))
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
