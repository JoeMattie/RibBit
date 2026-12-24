#!/usr/bin/env python3
"""Draws the app's icon files from the two drawings of the frog.

  make_icons.py            writes AppIcon.icns for the Mac and RibBit.ico for Windows
  make_icons.py --check    fails when these files do not show what this script draws

The frog is 8 by 8 squares. Every size is drawn by itself, with squares, gaps and corners of whole pixels,
so nothing blurs. In a frog of 64 pixels or more the squares have gaps between them, and in a smaller one none.
"""

import struct
import sys
import xml.etree.ElementTree as ElementTree
import zlib
from fractions import Fraction
from pathlib import Path

HERE = Path(__file__).resolve().parent
SQUARES = 8
SMALLEST_WITH_GAPS = 64

WINDOWS_SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]

# macOS 26 and later put a grey, shaded tile behind an icon that has none, and shrink the icon to fit on it,
# which blurs. So the frog brings a plain tile of its own. When its edge is exactly here, macOS moves no pixel.
TILE = bytes.fromhex("000000")
TILE_CORNER = Fraction(9, 40)  # Of the width of the tile, as in Apple's own template.
# The names are those that Apple's iconutil gives. Each has its size, the empty edge round the tile, and the size
# of the frog. The two smallest always go onto a grey tile, so ours fills them, which leaves only a thin grey ring.
MAC_IMAGES = {
    "ic04": (16, 0, 16),       # 16
    "ic11": (32, 2, 24),       # 16 on a sharp screen
    "ic05": (32, 0, 24),       # 32
    "ic12": (64, 6, 40),       # 32 on a sharp screen
    "ic07": (128, 12, 80),     # 128
    "ic13": (256, 24, 160),    # 128 on a sharp screen
    "ic08": (256, 25, 160),    # 256
    "ic14": (512, 50, 320),    # 256 on a sharp screen
    "ic09": (512, 50, 320),    # 512
    "ic10": (1024, 100, 640),  # 512 on a sharp screen
}


class Frog:
    """The coloured squares of a drawing, with the gap and the corner as shares of one square."""

    def __init__(self, file):
        self.colours = {}
        for square in ElementTree.parse(file).getroot():
            place = int(float(square.get("x"))), int(float(square.get("y")))
            self.colours[place] = bytes.fromhex(square.get("fill").removeprefix("#"))
            self.gap = 1 - Fraction(square.get("width"))
            self.corner = Fraction(square.get("rx", "0"))


class Picture:
    """Rows of red, green, blue and alpha. Empty at first."""

    def __init__(self, size):
        self.size = size
        self.pixels = bytearray(4 * size * size)

    def add_square(self, left, top, width, corner, colour, behind=None):
        """Without a colour behind it, the edge of a round corner is partly transparent."""
        def pixel(alpha):
            if behind is None:
                return colour + bytes([alpha])
            return bytes((alpha * new + (255 - alpha) * old + 127) // 255 for new, old in zip(colour, behind)) + b"\xff"

        for y in range(width):
            from_edge = min(y, width - 1 - y)
            curve = [pixel(corner_alpha(x, from_edge, corner)) for x in range(corner)] if from_edge < corner else []
            row = b"".join(curve) + pixel(255) * (width - 2 * len(curve)) + b"".join(reversed(curve))
            start = 4 * (self.size * (top + y) + left)
            self.pixels[start : start + len(row)] = row

    def add_frog(self, size, behind=None):
        """In the middle. When an edge cannot be even, the pixel that is left over is on the right and below."""
        frog = Frog(HERE / ("ribbit-frog-slots.svg" if size >= SMALLEST_WITH_GAPS else "ribbit-frog.svg"))
        step = size // SQUARES
        gap = max(1, round(frog.gap * step)) if frog.gap else 0
        start = (self.size - SQUARES * step + gap) // 2
        for (column, row), colour in frog.colours.items():
            self.add_square(start + column * step, start + row * step, step - gap, round(frog.corner * step), colour,
                            behind)


def corner_alpha(x, y, corner):
    """How much of a pixel lies inside a round corner whose centre is at (corner, corner)."""
    far, near = corner - x, corner - y
    if far**2 + near**2 <= corner**2:
        return 255
    if (far - 1) ** 2 + (near - 1) ** 2 >= corner**2:
        return 0
    parts = 16
    steps = [2 * i + 1 for i in range(parts)]  # In halves of a part, so that all numbers are whole.
    inside = sum((2 * parts * far - i) ** 2 + (2 * parts * near - j) ** 2 <= (2 * parts * corner) ** 2
                 for i in steps for j in steps)
    return round(255 * inside / parts**2)


def windows_picture(size):
    picture = Picture(size)
    picture.add_frog(size)
    return picture


def mac_picture(name):
    size, edge, frog_size = MAC_IMAGES[name]
    width = size - 2 * edge
    picture = Picture(size)
    picture.add_square(edge, edge, width, round(TILE_CORNER * width), TILE)
    picture.add_frog(frog_size, behind=TILE)
    return picture


def png(picture):
    def chunk(name, data):
        return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", picture.size, picture.size, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(png_rows(picture), 9)) + chunk(b"IEND", b""))


def png_rows(picture):
    width = 4 * picture.size
    return b"".join(b"\0" + picture.pixels[start : start + width] for start in range(0, len(picture.pixels), width))


def windows_bitmap(picture):
    """Rows from bottom to top, then one bit for each pixel, which is set when the pixel is empty."""
    size = picture.size
    colours, empty = b"", b""
    for y in reversed(range(size)):
        row = [picture.pixels[4 * (size * y + x) :][:4] for x in range(size)]
        colours += b"".join(bytes([blue, green, red, alpha]) for red, green, blue, alpha in row)
        bits = "".join("0" if pixel[3] else "1" for pixel in row).ljust((size + 31) // 32 * 32, "0")
        empty += int(bits, 2).to_bytes(len(bits) // 8, "big")
    return struct.pack("<IiiHHIIiiII", 40, size, 2 * size, 1, 32, 0, 0, 0, 0, 0, 0) + colours + empty


def mac_bitmap(picture):
    """All alpha values, then all red, green and blue ones. Three or more equal ones in a row are written as one."""
    packed = b"ARGB"
    for channel in (3, 0, 1, 2):
        values = picture.pixels[channel::4]
        position = 0
        while position < len(values):
            run = 1
            while run < 130 and position + run < len(values) and values[position + run] == values[position]:
                run += 1
            packed += bytes([run + 125, values[position]]) if run > 2 else bytes([run - 1]) + values[position:][:run]
            position += run
    # macOS does not read the last few bytes, which would lose some of the blue.
    return packed + bytes(8)


def windows_icon():
    images = [png(windows_picture(size)) if size == 256 else windows_bitmap(windows_picture(size))
              for size in WINDOWS_SIZES]
    start = 6 + 16 * len(images)
    icon = struct.pack("<HHH", 0, 1, len(images))
    for size, image in zip(WINDOWS_SIZES, images):
        icon += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(image), start)
        start += len(image)
    return icon + b"".join(images)


def mac_icon():
    parts = b""
    for name, (size, _, _) in MAC_IMAGES.items():
        # Only the two smallest cannot be PNG: macOS shows those as noise.
        image = mac_bitmap(mac_picture(name)) if name in ("ic04", "ic05") else png(mac_picture(name))
        parts += name.encode() + struct.pack(">I", 8 + len(image)) + image
    return b"icns" + struct.pack(">I", 8 + len(parts)) + parts


def images_in(icon):
    """The images in either kind of file, by what the file says about each."""
    images = {}
    if icon.startswith(b"icns"):
        start = 8
        while start < len(icon):
            name, length = struct.unpack_from(">4sI", icon, start)
            images[name.decode()] = icon[start + 8 : start + length]
            start += length
    else:
        for i in range(struct.unpack_from("<H", icon, 4)[0]):
            *about, length, start = struct.unpack_from("<BBBBHHII", icon, 6 + 16 * i)
            images[tuple(about)] = icon[start : start + length]
    return images


def unpacked(image):
    """A PNG with its rows unpacked, because not every version of zlib packs them in the same way."""
    if not image.startswith(b"\x89PNG"):
        return image
    length = struct.unpack_from(">I", image, 33)[0]
    return image[:33] + zlib.decompress(image[41 : 41 + length])


def shows_the_same(icon, other):
    first, second = ([(about, unpacked(image)) for about, image in images_in(file).items()] for file in (icon, other))
    return first == second


def main():
    if sys.argv[1:] not in ([], ["--check"]):
        sys.exit("make_icons: use it without options, or with --check")
    for name, icon in {"AppIcon.icns": mac_icon(), "RibBit.ico": windows_icon()}.items():
        if not sys.argv[1:]:
            (HERE / name).write_bytes(icon)
        elif not shows_the_same(icon, (HERE / name).read_bytes()):
            sys.exit(f"make_icons: {name} is not what this script draws. Run it without --check and look at the result")


if __name__ == "__main__":
    main()
