"""The editor shortcut's icon: the game's checkered flag (read from mx.exe, never changed) with a gold EDITOR banner, so
the two shortcuts look different. Writes launcher/editor.ico (all sizes) and launcher/editor-preview.png.

    python launcher/make_icon.py "C:/Program Files (x86)/MX Simulator/mx.exe"
"""
import io
import struct
import sys
from pathlib import Path

import pefile
from PIL import Image, ImageDraw, ImageFont

GOLD = (255, 210, 74, 255)  # the mod's panel gold (1.0, 0.824, 0.290)
INK = (20, 20, 20, 255)
HERE = Path(__file__).parent


def game_flag(exe: str) -> Image.Image:
    """The largest image in mx.exe's icon, as RGBA."""
    pe = pefile.PE(exe)
    icons, group = {}, None
    for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
        for e in t.directory.entries:
            for lang in e.directory.entries:
                data = pe.get_data(lang.data.struct.OffsetToData, lang.data.struct.Size)
                if t.id == 3:
                    icons[e.id] = data
                elif t.id == 14 and group is None:
                    group = data
    count = struct.unpack_from('<H', group, 4)[0]
    best = max((struct.unpack_from('<BBBBHHIH', group, 6 + i * 14) for i in range(count)), key=lambda x: x[0] or 256)
    w, h, c, r, planes, bits, size, nid = best
    ico = struct.pack('<HHH', 0, 1, 1) + struct.pack('<BBBBHHII', w, h, c, r, planes, bits, size, 22) + icons[nid]
    return Image.open(io.BytesIO(ico)).convert('RGBA')


def font(px: int) -> ImageFont.FreeTypeFont:
    for name in ("seguibl.ttf", "arialbd.ttf", "segoeuib.ttf"):
        try:
            return ImageFont.truetype(name, px)
        except OSError:
            continue
    return ImageFont.load_default()


def big_icon(flag: Image.Image, size: int) -> Image.Image:
    """Flag on top, a gold EDITOR banner across its lower part."""
    im = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    f = flag.resize((size, size), Image.LANCZOS)
    im.alpha_composite(f, (0, -round(size * 0.06)))
    d = ImageDraw.Draw(im)
    top, bottom = round(size * 0.62), round(size * 0.92)
    pad = round(size * 0.03)
    d.rounded_rectangle((pad, top, size - pad, bottom), radius=round(size * 0.07), fill=GOLD,
                        outline=INK, width=max(1, round(size * 0.025)))
    text = "EDITOR"
    px = round((bottom - top) * 0.78)
    while px > 4:
        fnt = font(px)
        box = d.textbbox((0, 0), text, font=fnt)
        if box[2] - box[0] <= size - 2 * pad - round(size * 0.08):
            break
        px -= 1
    box = d.textbbox((0, 0), text, font=fnt)
    tx = (size - (box[2] - box[0])) / 2 - box[0]
    ty = (top + bottom) / 2 - (box[1] + box[3]) / 2
    d.text((tx, ty), text, font=fnt, fill=INK)
    return im


def small_icon(flag: Image.Image, size: int) -> Image.Image:
    """Too small for a word: the flag with a gold E badge in the lower right."""
    im = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    im.alpha_composite(flag.resize((size, size), Image.LANCZOS))
    d = ImageDraw.Draw(im)
    b = round(size * 0.58)
    x0, y0 = size - b, size - b
    d.rounded_rectangle((x0, y0, size - 1, size - 1), radius=max(1, round(b * 0.22)), fill=GOLD, outline=INK,
                        width=1)
    fnt = font(round(b * 0.86))
    box = d.textbbox((0, 0), "E", font=fnt)
    d.text((x0 + (b - (box[2] - box[0])) / 2 - box[0], y0 + (b - (box[3] - box[1])) / 2 - box[1]), "E", font=fnt,
           fill=INK)
    return im


def main() -> None:
    flag = game_flag(sys.argv[1])
    sizes = [16, 24, 32, 48, 64, 128, 256]
    images = [small_icon(flag, s) if s <= 32 else big_icon(flag, s) for s in sizes]
    # Pillow writes every size from the largest frame unless each is given: append_images keeps them as drawn.
    images[-1].save(HERE / "editor.ico", sizes=[(s, s) for s in sizes], append_images=images[:-1])
    sheet = Image.new('RGBA', (sum(sizes) + 20 * len(sizes), 276), (60, 60, 70, 255))
    x = 10
    for s, im in zip(sizes, images):
        sheet.alpha_composite(im, (x, 10))
        x += s + 20
    sheet.save(HERE / "editor-preview.png")
    print("wrote", HERE / "editor.ico")


if __name__ == "__main__":
    main()
