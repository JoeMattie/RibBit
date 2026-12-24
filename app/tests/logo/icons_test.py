"""Looks at the pixels of the app's icon files, and tests that make_icons.py notices a file that has changed."""

import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

APP = Path(__file__).resolve().parents[2]
LOGO = APP / "logo"
sys.dont_write_bytecode = True
sys.path[:0] = [str(LOGO), str(APP / "standalone")]
import check_package  # noqa: E402
import make_icons  # noqa: E402

EMPTY = (0, 0, 0, 0)
TILE = (*make_icons.TILE, 255)
SQUARES = [(column, row) for row in range(8) for column in range(8)]


def frog_of(name):
    """The colours of the drawing, read in another way than the script does it."""
    drawing = (LOGO / name).read_text(encoding="utf-8")
    squares = re.findall(r'<rect x="(\d+)[.\d]*" y="(\d+)[.\d]*" [^>]*fill="#(..)(..)(..)"', drawing)
    return {(int(x), int(y)): (*(int(part, 16) for part in colour), 255) for x, y, *colour in squares}


FROG = frog_of("ribbit-frog.svg")


class Image:
    """One image out of an icon file, as a system would read it."""

    def __init__(self, data, size=None):
        if data.startswith(b"\x89PNG"):
            self.size = struct.unpack_from(">I", data, 16)[0]
            rows = make_icons.unpacked(data)[33:]
            step = 4 * self.size + 1
            pixels = b"".join(rows[step * y + 1 : step * (y + 1)] for y in range(self.size))
        elif data.startswith(b"ARGB"):
            self.size = size
            count = size**2
            values = self.unpack(data[4:], 4 * count)
            alpha, *colours = (values[count * i : count * (i + 1)] for i in range(4))
            pixels = bytes(value for pixel in zip(*colours, alpha) for value in pixel)
        else:
            self.size = struct.unpack_from("<i", data, 4)[0]
            step = 4 * self.size
            rows = [data[40 + step * y :][:step] for y in reversed(range(self.size))]
            pixels = bytes(row[i + part] for row in rows for i in range(0, step, 4) for part in (2, 1, 0, 3))
        self.pixels = list(struct.iter_unpack("4B", pixels))

    @staticmethod
    def unpack(data, count):
        values, position = b"", 0
        while len(values) < count:
            control = data[position]
            if control < 128:
                values += data[position + 1 :][: control + 1]
                position += control + 2
            else:
                values += data[position + 1 : position + 2] * (control - 125)
                position += 2
        return values

    def at(self, x, y):
        return self.pixels[self.size * y + x]

    def part(self, left, top, width):
        return [self.at(x, y) for y in range(top, top + width) for x in range(left, left + width)]


class Icons(unittest.TestCase):
    def check_frog(self, image, frog_size, behind):
        """In every square, the right colour. Between the squares only what is behind the frog, and no blur."""
        step, start = frog_size // 8, (image.size - frog_size) // 2
        self.assertEqual(image.size - frog_size, 2 * start)
        gaps = frog_size >= 64
        for column, row in SQUARES:
            place = start + column * step, start + row * step
            colour = FROG.get((column, row), behind)
            with self.subTest(size=image.size, square=(column, row)):
                if not gaps:
                    self.assertEqual({colour}, set(image.part(*place, step)))
                    continue
                # A line through the middle of the square: a gap, the colour, a gap, and nothing in between.
                across = [image.at(place[0] + i, place[1] + step // 2) for i in range(step)]
                down = [image.at(place[0] + step // 2, place[1] + i) for i in range(step)]
                for line in (across, down):
                    self.assertLessEqual(set(line), {colour, behind})
                    if colour != behind:
                        gap = line.count(behind)
                        self.assertIn(gap, range(1, step // 8 + 1))
                        self.assertLessEqual(abs(line[:step // 2].count(behind) - line[step // 2:].count(behind)), 1)

    def test_every_size_for_windows(self):
        images = make_icons.images_in((LOGO / "RibBit.ico").read_bytes())
        self.assertEqual([16, 20, 24, 32, 40, 48, 64, 128, 0], [width for width, *_ in images])
        for (width, height, *_), data in images.items():
            image = Image(data)
            self.assertEqual((width or 256, height or 256), (image.size, image.size))
            self.check_frog(image, image.size // 8 * 8, EMPTY)
            if image.size < 64:
                self.assertLessEqual(set(image.pixels), {*FROG.values(), EMPTY})

    def test_every_size_for_the_mac(self):
        sizes = {"ic04": 16, "ic05": 32, "ic07": 128, "ic08": 256, "ic09": 512,
                 "ic11": 32, "ic12": 64, "ic13": 256, "ic14": 512, "ic10": 1024}
        images = {name: Image(data, sizes[name]) for name, data in
                  make_icons.images_in((LOGO / "AppIcon.icns").read_bytes()).items()}
        self.assertEqual(sizes, {name: image.size for name, image in images.items()})
        for name, image in images.items():
            with self.subTest(name=name):
                if name == "ic04":  # The frog fills it, and the round corners of the tile are part of it.
                    self.assertLessEqual({p for p in image.pixels if p[3] == 255}, {*FROG.values(), TILE})
                    continue
                self.check_frog(image, make_icons.MAC_IMAGES[name][2], TILE)
                # The tile: straight edges without blur, all four alike.
                middle = image.size // 2
                edge = [image.at(x, middle)[3] for x in range(image.size)].index(255)
                for line in ([image.at(x, middle) for x in range(image.size)],
                             [image.at(middle, y) for y in range(image.size)]):
                    self.assertEqual([EMPTY] * edge + [TILE], line[: edge + 1])
                    self.assertEqual([TILE] + [EMPTY] * edge, line[-edge - 1 :])

    def test_both_drawings_are_the_same_frog(self):
        self.assertEqual(58, len(FROG))
        self.assertEqual(FROG, frog_of("ribbit-frog-slots.svg"))

    def test_the_check_notices_another_drawing(self):
        with tempfile.TemporaryDirectory() as folder:
            logo = Path(folder) / "logo"
            shutil.copytree(LOGO, logo)
            check = [sys.executable, "-B", str(logo / "make_icons.py"), "--check"]
            self.assertEqual(0, subprocess.run(check).returncode)
            drawing = logo / "ribbit-frog.svg"
            drawing.write_text(drawing.read_text(encoding="utf-8").replace("#ff4b7d", "#ff4b7e"), encoding="utf-8")
            refused = subprocess.run(check, capture_output=True, text=True)
            self.assertNotEqual(0, refused.returncode)
            self.assertIn("AppIcon.icns is not what this script draws", refused.stderr)


class ProgramWithIcons:
    """Holds icons as a Windows program does: lists of the sizes, and the images that they name by number."""

    def __init__(self, *icons):
        self.images, self.lists = [], []
        for icon in icons:
            entries = b""
            for about, image in icon:
                self.images.append((len(self.images) + 1, image))
                entries += struct.pack("<BBBBHHIH", *about, len(image), len(self.images))
            self.lists.append((len(self.lists), struct.pack("<HHH", 0, 1, len(icon)) + entries))

    def resources(self, kind):
        return {3: self.images, 14: self.lists}[kind]


class IconInWindowsProgram(unittest.TestCase):
    def refuses(self, *icons):
        with self.assertRaises(SystemExit):
            check_package.check_windows_icon(ProgramWithIcons(*icons))

    def test_what_the_package_check_accepts(self):
        ours = list(make_icons.images_in((LOGO / "RibBit.ico").read_bytes()).items())
        check_package.check_windows_icon(ProgramWithIcons(ours, ours))
        self.refuses()
        self.refuses(ours)
        self.refuses(ours, ours[1:])
        self.refuses(ours[:-1], ours)
        self.refuses(ours, [(about, image[:-1] + b"\1") for about, image in ours])


if __name__ == "__main__":
    unittest.main()
