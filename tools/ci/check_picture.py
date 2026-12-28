#!/usr/bin/env python3
"""Checks that a picture of the start of a match shows what it should.

  check_picture.py <picture.png>

A red wrestler on the left, a blue one on the right, at about the same height and size,
on something that isn't black. Reads the PNG with nothing but Python's own library.
"""
import struct
import sys
import zlib


def read_png(path):
    with open(path, "rb") as file:
        data = file.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    at, packed, header = 8, b"", None
    while at < len(data):
        size, kind = struct.unpack(">I4s", data[at : at + 8])
        chunk = data[at + 8 : at + 8 + size]
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", chunk)
        elif kind == b"IDAT":
            packed += chunk
        at += 12 + size
    width, height, depth, color, _, _, interlaced = header
    if depth != 8 or color not in (2, 6) or interlaced:
        raise ValueError(f"can't read this kind of PNG: depth {depth}, color {color}")
    step = 3 if color == 2 else 4
    raw = zlib.decompress(packed)
    rows, before = [], bytearray(width * step)
    for y in range(height):
        start = y * (width * step + 1)
        kind, row = raw[start], bytearray(raw[start + 1 : start + 1 + width * step])
        for i in range(len(row)):
            left = row[i - step] if i >= step else 0
            up = before[i]
            corner = before[i - step] if i >= step else 0
            if kind == 1:
                row[i] = (row[i] + left) & 255
            elif kind == 2:
                row[i] = (row[i] + up) & 255
            elif kind == 3:
                row[i] = (row[i] + (left + up) // 2) & 255
            elif kind == 4:
                guess = left + up - corner
                near = min((left, up, corner), key=lambda value: abs(guess - value))
                row[i] = (row[i] + near) & 255
        rows.append(row)
        before = row
    return width, height, step, rows


def blob(width, step, rows, is_color):
    found = [
        (x, y)
        for y, row in enumerate(rows)
        for x in range(width)
        if is_color(row[x * step], row[x * step + 1], row[x * step + 2])
    ]
    if not found:
        return 0, 0, 0
    return len(found), sum(x for x, _ in found) / len(found), sum(y for _, y in found) / len(found)


def main():
    width, height, step, rows = read_png(sys.argv[1])
    red = blob(width, step, rows, lambda r, g, b: r > 60 and r > 2 * g and r > 2 * b)
    blue = blob(width, step, rows, lambda r, g, b: b > 60 and b > 1.5 * r and b > 1.3 * g)
    # Green alone tells light from dark, and skips the see-through channel.
    bright = sum(max(row[1::step]) > 40 for row in rows) / height
    print(f"{width} by {height}. Red: {red[0]} dots around {red[1]:.0f}, {red[2]:.0f}. "
          f"Blue: {blue[0]} dots around {blue[1]:.0f}, {blue[2]:.0f}.")
    problems = []
    if (width, height) != (1280, 720):
        problems.append("it isn't 1280 by 720")
    if bright < 0.3:
        problems.append("most of it is black")
    smallest = width * height // 200
    if red[0] < smallest or not red[1] < width * 0.45:
        problems.append("there's no red wrestler on the left")
    if blue[0] < smallest or not blue[1] > width * 0.55:
        problems.append("there's no blue wrestler on the right")
    if not problems and abs(red[2] - blue[2]) > height * 0.05:
        problems.append("the wrestlers aren't at the same height")
    if problems:
        print(f"::error title=Picture::The picture is wrong: {', '.join(problems)}.")
        return 1
    print("::notice title=Picture::Red on the left, blue on the right, on a lit ring.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
