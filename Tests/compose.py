"""Superpose l'interface (<image>.ui) à la scène (<image>, PPM) : python3 compose.py image.ppm sortie.png regular.ttf bold.ttf"""
import sys
from PIL import Image, ImageChops, ImageDraw, ImageFont

ppm, target, regular, bold = sys.argv[1:5]
SS = 2
screen = Image.open(ppm).convert("RGBA").resize((1920 * SS, 1080 * SS), Image.LANCZOS)
data, at, icons, clips, fonts = open(ppm + ".ui", "rb").read(), 0, {}, [], {}


def paste(layer, x, y):
    if clips:
        cx, cy, cw, ch = clips[-1]
        mask = Image.new("L", layer.size, 0)
        ImageDraw.Draw(mask).rectangle([cx - x, cy - y, cx + cw - x, cy + ch - y], fill=255)
        layer.putalpha(ImageChops.multiply(layer.getchannel("A"), mask))
    screen.alpha_composite(layer, (max(0, x), max(0, y)), (max(0, -x), max(0, -y)))


while at < len(data):
    end = data.index(b"\n", at)
    part = data[at:end].decode().split("\t")
    at = end + 1
    if part[0] == "I":
        size = int(part[2])
        icons[part[1]] = Image.frombytes("RGBA", (size, size), data[at:at + size * size * 4], "raw", "BGRA")
        at += size * size * 4
        continue
    kind, (x, y, w, h) = int(part[1]), [float(v) * SS for v in part[2:6]]
    color, border = int(part[6]), int(part[7])
    radius, stroke, size = [float(v) * SS for v in part[8:11]]
    rgba = lambda c: ((c >> 16) & 255, (c >> 8) & 255, c & 255, c >> 24)
    if kind == 3:
        clips.append((int(x), int(y), int(w), int(h)))
    elif kind == 4:
        clips.pop()
    elif w < 1 or h < 1 or x > screen.width or y > screen.height or x + w < 0 or y + h < 0:
        continue
    elif kind == 0:
        layer = Image.new("RGBA", (int(w) + 1, int(h) + 1))
        ImageDraw.Draw(layer).rounded_rectangle([0, 0, w, h], radius, rgba(color) if color >> 24 else None, rgba(border) if stroke and border >> 24 else None, int(stroke))
        paste(layer, int(x), int(y))
    elif kind == 1 and part[12] in icons:
        layer = icons[part[12]].resize((max(1, int(w)), max(1, int(h))), Image.LANCZOS)
        tint = rgba(color)
        if tint != (255, 255, 255, 255):
            layer = Image.merge("RGBA", [c.point(lambda v, t=t: v * t // 255) for c, t in zip(layer.split(), tint)])
        paste(layer, int(x), int(y))
    elif kind == 2:
        key = (part[11] == "1", round(size))
        font = fonts.setdefault(key, ImageFont.truetype(bold if key[0] else regular, key[1]))
        layer = Image.new("RGBA", (int(w * 1.1) + 8, int(size * 1.5)))
        ImageDraw.Draw(layer).text((0, 0), part[12], rgba(color), font)
        paste(layer, int(x), int(y))
screen.convert("RGB").resize((1920, 1080), Image.LANCZOS).save(target)
