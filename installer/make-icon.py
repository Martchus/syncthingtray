#!/usr/bin/env python3
"""Generate syncthingtray.ico from the bundled PNG icon for the Inno Setup installer.

Usage: python make-icon.py <png> <ico>

The source PNG (256x256) is downscaled with Pillow to the sizes Windows
explorer and the Add/Remove Programs list display. The repository does not
ship an .ico, so CI runs this script before compiling the installer.
"""

import sys

from PIL import Image

SIZES = [(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)]


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: make-icon.py <png> <ico>", file=sys.stderr)
        return 2
    source, destination = sys.argv[1], sys.argv[2]
    with Image.open(source) as image:
        image = image.convert("RGBA")
        image.save(destination, format="ICO", sizes=SIZES)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
