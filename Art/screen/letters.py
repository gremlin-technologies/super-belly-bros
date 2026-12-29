"""The letters on the screen: the same fat pen as the hit words, as a font of our own.

Every letter is a few strokes on a grid 10 tall, in the order a hand draws them. Capitals and small
letters are both capitals. The small ones lean a little the other way, so a word with both looks
drawn and not typed.
"""
import numpy as np
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from shapely import MultiPoint, set_precision, unary_union
from shapely.geometry.polygon import orient

from words.words import LETTERS as HIT_LETTERS, round_off

PEN = 0.98
UNIT = 70.0

LETTERS = dict(HIT_LETTERS)
LETTERS.update({
    "C": (8.2, [[(7.7, 8.4), (5.4, 10.1), (2.2, 9.3), (0, 5.2), (1.6, 1.0), (4.8, -0.1), (8, 1.6)]]),
    "D": (8.6, [[(0.4, 10), (0, 0)], [(0.3, 9.9), (4.6, 9.7), (8.2, 7.2), (8.3, 3.2), (4.8, 0.3), (0, 0)]]),
    "F": (6.6, [[(0.3, 10), (0, 0)], [(0.3, 9.9), (6.5, 10.2)], [(0.2, 5.1), (5.2, 5.3)]]),
    "G": (8.8, [[(7.8, 8.5), (5.4, 10.1), (2.2, 9.3), (0, 5.2), (1.6, 1.0), (4.9, -0.1), (8.2, 1.4), (8.3, 4.5)], [(5, 4.6), (8.6, 4.5)]]),
    "I": (2.2, [[(1.2, 10.1), (1, 0)]]),
    "J": (6.6, [[(5.6, 10.2), (5.9, 3), (4.6, 0.2), (1.8, 0), (0, 2.4)]]),
    "Q": (9.4, [[(4.5, 10), (1.4, 8.8), (0, 5.2), (1.2, 1.4), (4.4, 0), (7.6, 1.3), (9, 5), (7.7, 8.7), (4.5, 10)], [(5.6, 2.8), (9.2, -0.8)]]),
    "S": (7.4, [[(6.8, 8.7), (4.4, 10.2), (1.4, 9.5), (0.5, 7.2), (3.6, 5.4), (6.9, 3.6), (6.5, 0.9), (3.4, -0.2), (0, 1.5)]]),
    "T": (8.0, [[(0, 9.9), (8, 10.2)], [(4.1, 10), (3.9, 0)]]),
    "V": (8.6, [[(0, 10.2), (4.3, 0)], [(4.3, 0), (8.6, 10.2)]]),
    "X": (8.2, [[(0.2, 10), (8, 0)], [(7.8, 10.2), (0, 0)]]),
    "Y": (8.2, [[(0, 10.1), (4.1, 5)], [(8.1, 10.2), (4.1, 5), (3.8, 0)]]),
    "Z": (7.8, [[(0.3, 10), (7.5, 10.1)], [(7.5, 10.1), (0, 0)], [(0, 0), (7.8, 0.1)]]),
    "0": (7.8, [[(4, 10), (1, 8.6), (0, 5), (1, 1.3), (3.9, 0), (6.8, 1.3), (7.8, 5), (6.8, 8.7), (4, 10)]]),
    "1": (4.4, [[(0, 7.8), (2.9, 10.1)], [(2.9, 10.1), (2.6, 0)]]),
    "2": (7.2, [[(0.3, 8), (2, 10), (5.4, 9.9), (6.8, 7.4), (4.6, 4.2), (0, 0.1)], [(0, 0.1), (7.2, 0)]]),
    "3": (7.0, [[(0.4, 9.2), (3.4, 10.2), (6.3, 8.6), (5.6, 6), (2.6, 5.3)], [(2.6, 5.3), (6.4, 4.6), (6.9, 2), (4.2, -0.1), (0, 0.9)]]),
    "4": (7.8, [[(4.9, 10.1), (0, 3.2)], [(0, 3.2), (7.8, 3.4)], [(5.8, 6.4), (5.6, 0)]]),
    "5": (7.0, [[(6.3, 10), (1, 9.9)], [(1, 9.9), (0.6, 5.8)], [(0.6, 5.8), (3.8, 6.6), (6.8, 4.6), (6.4, 1.3), (3.2, -0.2), (0, 0.9)]]),
    "6": (7.4, [[(5.8, 9.8), (2, 7.8), (0.1, 3.8), (1.4, 0.5), (4.2, 0), (7, 1.6), (6.6, 4.6), (3.6, 5.7), (0.6, 4)]]),
    "7": (7.2, [[(0, 9.9), (7.2, 10)], [(7.2, 10), (2.6, 0)]]),
    "8": (7.4, [[(3.7, 5.5), (0.9, 6.9), (1.2, 9.3), (3.8, 10.2), (6.4, 9.2), (6.4, 6.9), (3.7, 5.5)], [(3.7, 5.5), (0.2, 3.8), (0.4, 1), (3.7, -0.2), (7, 1), (7.1, 3.8), (3.7, 5.5)]]),
    "9": (7.4, [[(6.9, 6.2), (3.8, 4.4), (0.7, 5.8), (0.6, 8.6), (3.4, 10.2), (6.4, 9), (6.9, 6.2), (6.2, 2.8), (3.6, 0)]]),
    "?": (6.4, [[(0, 8), (1.6, 10), (4.8, 10), (6.3, 7.8), (4.6, 5.6), (3.1, 4.6), (3, 3.4)], [(2.8, 0.3), (2.85, 0.2)]]),
    ".": (1.6, [[(0.8, 0.3), (0.85, 0.2)]]),
    ",": (1.8, [[(1.2, 0.5), (0.4, -1.5)]]),
    ":": (1.8, [[(0.9, 6.3), (0.95, 6.2)], [(0.8, 1.2), (0.85, 1.1)]]),
    "'": (1.6, [[(1, 10.2), (0.7, 7.8)]]),
    '"': (4.0, [[(0.8, 10.2), (0.6, 7.8)], [(3.4, 10.2), (3.2, 7.8)]]),
    "-": (4.8, [[(0.2, 4.8), (4.6, 5)]]),
    "+": (6.4, [[(3.2, 7.8), (3.1, 1.8)], [(0, 4.7), (6.4, 4.9)]]),
    "/": (5.6, [[(5.4, 10.6), (0, -0.8)]]),
    "(": (3.4, [[(3.2, 11), (0.4, 8), (0.3, 2.4), (3.2, -1)]]),
    ")": (3.4, [[(0.2, 11), (3, 8), (3.1, 2.4), (0.2, -1)]]),
    "<": (6.0, [[(5.8, 8.4), (0.4, 4.9)], [(0.4, 4.9), (5.8, 1.4)]]),
    ">": (6.0, [[(0.2, 8.4), (5.6, 4.9)], [(5.6, 4.9), (0.2, 1.4)]]),
    "%": (9.6, [[(8.4, 10.2), (1.2, -0.2)], [(1.8, 9.6), (0.6, 8.2), (1.8, 6.8), (3.1, 8.2), (1.8, 9.6)], [(7.8, 3.2), (6.6, 1.8), (7.8, 0.4), (9.1, 1.8), (7.8, 3.2)]]),
    "&": (8.8, [[(8.4, 0), (2, 7.2), (2.4, 9.6), (4.6, 10), (5.4, 8), (0.6, 3.6), (0.8, 0.9), (3.6, -0.2), (7.2, 1.6), (8.4, 4.6)]]),
    "#": (8.4, [[(3, 9.8), (1.8, 0.2)], [(6.8, 9.8), (5.6, 0.2)], [(0.4, 6.8), (8.4, 6.9)], [(0, 3.2), (8, 3.3)]]),
    "=": (6.0, [[(0.1, 6.4), (5.9, 6.6)], [(0, 3.4), (5.9, 3.5)]]),
    "_": (6.0, [[(0, -1), (6, -1)]]),
    "\u2026": (7.0, [[(0.8, 0.3), (0.85, 0.2)], [(3.5, 0.3), (3.55, 0.2)], [(6.2, 0.3), (6.25, 0.2)]]),
})


def ink(lines, seed):
    """The outline of what the pen leaves. It is pressed harder at the start of a stroke."""
    rng = np.random.RandomState(seed)
    turns = np.linspace(0, 2 * np.pi, 20, endpoint=False)
    around = np.stack([np.cos(turns), np.sin(turns)], -1)
    pieces = []
    for line in lines:
        line = round_off(np.array(line, float))
        far = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
        share = far / max(far[-1], 1e-6)
        wide = PEN * (1.07 - 0.15 * share + 0.04 * np.sin(5 * share + 6 * rng.rand()))
        spots = [spot + width * around for spot, width in zip(line, wide)]
        pieces += [MultiPoint(np.concatenate([a, b])).convex_hull for a, b in zip(spots[:-1], spots[1:])]
    return unary_union(pieces).simplify(0.035)


def shape_of(letter, small=False):
    wide, lines = LETTERS[letter]
    seed = ord(letter) + (500 if small else 0)
    rng = np.random.RandomState(seed)
    lean = np.radians((2.6 if small else -1.6) + 1.6 * (rng.rand() - 0.5))
    if not letter.isalpha():
        lean *= 0.4
    turn = np.array([[np.cos(lean), -np.sin(lean)], [np.sin(lean), np.cos(lean)]])
    middle = np.array([wide / 2, 5.0])
    drop = 0.22 if small else 0.0
    moved = [(np.array(line, float) - middle) @ turn.T + middle - np.array([0, drop]) for line in lines]
    return wide, ink(moved, seed)


def glyph(shape, left):
    """TrueType fills what goes around clockwise, and leaves out what goes the other way."""
    pen = TTGlyphPen(None)
    shape = set_precision(shape, 1e-4)
    for piece in getattr(shape, "geoms", [shape]):
        piece = orient(piece, sign=-1.0)
        for ring in [piece.exterior, *piece.interiors]:
            points = [(round((x + left) * UNIT), round(y * UNIT)) for x, y in ring.coords[:-1]]
            pen.moveTo(points[0])
            for point in points[1:]:
                pen.lineTo(point)
            pen.closePath()
    return pen.glyph()


def build_font(path):
    glyphs, widths, names = {".notdef": TTGlyphPen(None).glyph(), "space": TTGlyphPen(None).glyph()}, {}, {32: "space", 160: "space"}
    widths[".notdef"] = widths["space"] = (round(4.6 * UNIT), 0)
    # Room for the pen on both sides, and a little air.
    side = PEN + 0.42
    for letter in sorted(LETTERS):
        for small in ((False, True) if letter.isalpha() else (False,)):
            wide, shape = shape_of(letter, small)
            code = ord(letter.lower() if small else letter)
            name = f"uni{code:04X}"
            names[code] = name
            glyphs[name] = glyph(shape, side)
            widths[name] = (round((wide + 2 * side) * UNIT), round((shape.bounds[0] + side) * UNIT))
    names[0x2019] = names[ord("'")]
    order = [".notdef", "space"] + sorted(name for name in glyphs if name.startswith("uni"))
    font = FontBuilder(1000, isTTF=True)
    font.setupGlyphOrder(order)
    font.setupCharacterMap(names)
    font.setupGlyf(glyphs)
    font.setupHorizontalMetrics({name: widths[name] for name in order})
    font.setupHorizontalHeader(ascent=900, descent=-200)
    font.setupNameTable({"familyName": "Belly Ink", "styleName": "Regular", "uniqueFontIdentifier": "Belly Ink 1",
                         "fullName": "Belly Ink", "psName": "BellyInk-Regular", "version": "Version 1.0"})
    font.setupOS2(sTypoAscender=900, sTypoDescender=-200, usWinAscent=950, usWinDescent=250)
    font.setupPost()
    # The same letters always give the same file.
    font.font["head"].created = font.font["head"].modified = 3849984000
    font.font.recalcTimestamp = False
    font.save(path)
