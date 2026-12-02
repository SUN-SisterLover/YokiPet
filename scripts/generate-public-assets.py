"""Rebuild the public artwork and reminder chime using Pillow and the standard library."""
import math
import shutil
import struct
import wave
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
from windows_tray_icon import write_tray_portrait

ROOT = Path(__file__).resolve().parents[1] / "resources"
ASSETS = ROOT / "assets"
ICONS = ROOT / "icons"
MODEL = ASSETS / "models" / "standard"
for path in (ICONS, MODEL):
    path.mkdir(parents=True, exist_ok=True)

def canvas(size):
    return Image.new("RGBA", size, (0, 0, 0, 0))

# A mint paint drop, drawn from geometric primitives.
pet = canvas((512, 512))
p = ImageDraw.Draw(pet)
p.ellipse((68, 146, 444, 452), fill="#344956")
p.polygon([(76, 277), (256, 40), (437, 267)], fill="#344956")
p.ellipse((80, 150, 432, 439), fill="#9fe0d5")
p.polygon([(93, 267), (256, 60), (421, 267)], fill="#9fe0d5")
p.ellipse((163, 279, 182, 307), fill="#344956")
p.ellipse((329, 279, 348, 307), fill="#344956")
p.arc((227, 287, 285, 325), 8, 172, fill="#344956", width=8)
p.ellipse((132, 306, 168, 323), fill="#f3b8b7")
p.ellipse((345, 306, 381, 323), fill="#f3b8b7")
p.ellipse((190, 151, 211, 172), fill="#dff8ec")
pet.save(MODEL / "pet.png")
shutil.copyfile(ASSETS / "logo.png", ASSETS / "logo-mac.png")
for name in ("tray", "tray-mac"):
    pet.resize((256, 256), Image.Resampling.LANCZOS).save(ASSETS / (name + ".png"))
pet.save(ICONS / "icon.png")
for size in (128, 512):
    pet.resize((size, size), Image.Resampling.LANCZOS).save(ICONS / f"{size}x{size}.png")
with Image.open(ASSETS / "windows-icon.png") as windows_icon:
    windows_icon.save(ICONS / "icon.ico", sizes=[(n, n) for n in (16, 24, 32, 48, 64, 128, 256)])
write_tray_portrait(ASSETS)
pet.save(ICONS / "icon.icns")

def symbols():
    # Coordinates use each cell's own 24-unit grid.
    size = 96
    glyphs = []
    for index in range(26):
        img = canvas((size, size))
        draw = ImageDraw.Draw(img)
        def line(*points):
            draw.line([(x*4, y*4) for x, y in points], fill="white", width=7, joint="curve")
        def oval(x, y, r):
            draw.ellipse(((x-r)*4,(y-r)*4,(x+r)*4,(y+r)*4), outline="white", width=7)
        def box(x, y, w, h):
            draw.rounded_rectangle((4*x,4*y,4*(x+w),4*(y+h)), radius=7, outline="white", width=7)
        if index == 0:
            line((4,16),(4,5),(9,8),(15,8),(20,5),(20,16),(16,20),(8,20),(4,16))
        elif index == 1:
            oval(12,12,8); oval(12,12,3)
        elif index == 2:
            line((4,20),(17,7)); line((17,3),(17,9)); line((14,6),(20,6))
        elif index == 3:
            box(2,6,20,12); line((7,11),(9,11)); line((12,11),(17,11)); line((7,15),(17,15))
        elif index == 4:
            line((12,20),(3,11),(4,6),(8,5),(12,9),(16,5),(20,6),(21,11),(12,20))
        elif index in (5,6,7):
            box(3,4,18,13); line((6,16),(6,21),(11,17)); line((8,10),(16,10))
        elif index == 8:
            box(4,9,13,11); oval(18,13,3); line((7,5),(12,5))
        elif index == 9:
            line((4,15),(4,20),(20,20),(20,15)); line((12,16),(12,3)); line((7,8),(12,3),(17,8))
        elif index in (10,11):
            if index == 11: oval(12,12,10)
            line((6,12),(10,16),(18,7))
        elif index == 12:
            oval(12,12,9); line((8,10),(9,10)); line((15,10),(16,10)); line((8,14),(12,17),(16,14))
        elif index == 13:
            line((3,19),(3,5),(10,5),(12,8),(21,8),(21,19),(3,19))
        elif index == 14:
            box(6,7,12,14); line((4,7),(20,7)); line((9,4),(15,4))
        elif index in (15,18):
            if index == 15: oval(12,12,10)
            line((7,7),(17,17)); line((7,17),(17,7))
        elif index == 16:
            line((6,3),(21,12),(6,21),(6,3))
        elif index == 17:
            draw.arc((12,12,84,84), 25, 308, fill="white", width=7)
            line((19,3),(19,8),(14,8))
        elif index in (19,20):
            box(3,5,18,16); line((3,10),(21,10)); line((7,3),(7,8)); line((17,3),(17,8))
            if index == 20: line((8,15),(11,18),(16,13))
        elif index in (21,22):
            oval(12,13,8); line((12,8),(12,13),(16,15)); line((9,2),(15,2))
        elif index == 23:
            box(2,4,20,16); oval(8,9,2); line((4,18),(10,12),(14,16),(18,12),(21,16))
        elif index == 24:
            line((9,4),(18,7),(15,10),(15,14),(17,17),(6,13),(10,12),(12,7)); line((10,15),(6,21))
        else:
            line((4,3),(5,19),(10,15),(14,21),(17,19),(13,13),(20,12),(4,3))
        glyphs.append(img)
    sheet = canvas((size*len(glyphs),size))
    for i, glyph in enumerate(glyphs):
        sheet.paste(glyph,(i*size,0))
    sheet.save(ASSETS / "ui-symbols@4x.png")
    sheet.resize((24*len(glyphs),24), Image.Resampling.LANCZOS).save(ASSETS / "ui-symbols.png")

def wheel_petal():
    # Work in wheel coordinates: the petal is centered one unit above the hub.
    # Map back through draw_ring's quad dimensions and its 12 px texture padding.
    width, height = 214, 194
    half_angle = math.pi / 10
    depth = 0.68
    inner, outer = 1 - depth / 2, 1 + depth / 2
    sx = (width - 24) / (2 * outer * math.sin(half_angle) * 0.93)
    sy = (height - 24) / depth
    corner, half_gap = 0.072, 0.012
    up = -math.pi / 2

    def point(center, radius, angle):
        return (center[0] + radius * math.cos(angle),
                center[1] + radius * math.sin(angle))

    def arc(center, radius, start, end):
        steps = max(1, math.ceil(abs(end - start) / math.radians(2)))
        return [point(center, radius, start + (end - start) * i / steps)
                for i in range(steps + 1)]

    # Fillets meet the two concentric arcs and the straight gutter tangentially.
    outer_angle = up + half_angle - math.asin((corner + half_gap) / (outer - corner))
    inner_angle = up + half_angle - math.asin((corner + half_gap) / (inner + corner))
    hub = (0, 0)
    right = (arc(hub, outer, up, outer_angle)
             + arc(point(hub, outer - corner, outer_angle), corner, outer_angle, half_angle)
             + arc(point(hub, inner + corner, inner_angle), corner, half_angle, inner_angle + math.pi)
             + arc(hub, inner, inner_angle, up))
    outline = right + [(-x, y) for x, y in reversed(right)]
    scale = 4
    mask = Image.new("L", (width * scale, height * scale))
    points = [(round((width / 2 + x * sx) * scale - 0.5),
               round((height / 2 + (1 + y) * sy) * scale - 0.5)) for x, y in outline]
    ImageDraw.Draw(mask).polygon(points, fill=255)
    petal = Image.new("RGBA", (width, height), "#fffafa")
    petal.putalpha(mask.resize(petal.size, Image.Resampling.LANCZOS))
    return petal

def wheel():
    petal = wheel_petal()
    petal.save(ASSETS / "radial-petal.png")
    shadow = Image.new("RGBA", petal.size, (84,64,78))
    shadow.putalpha(petal.getchannel("A").filter(ImageFilter.GaussianBlur(4)).point(lambda a: a//3))
    shadow.save(ASSETS / "radial-petal-shadow.png")
    glow = canvas((192,192))
    d = ImageDraw.Draw(glow)
    for r in range(95,0,-1):
        d.ellipse((96-r,96-r,96+r,96+r), fill=(255,250,251,2*(95-r)))
    glow.save(ASSETS / "radial-center-glow.png")
    tile = canvas((96,96))
    ImageDraw.Draw(tile).rounded_rectangle((4,4,91,91),18,fill="#fff8fc",outline="#efd3e3",width=2)
    tile.save(ASSETS / "radial-tile.png")

def sound(name, notes):
    rate = 22050
    with wave.open(str(ASSETS / name), "wb") as audio:
        audio.setparams((1,2,rate,0,"NONE","not compressed"))
        for hz, length in notes:
            samples = bytearray()
            for i in range(int(rate*length)):
                t = i/rate
                envelope = min(1,t/.008)*math.exp(-6*t/length)*min(1,(length-t)/.015)
                samples += struct.pack("<h",round(6500*envelope*math.sin(2*math.pi*hz*t)))
            audio.writeframes(samples)

symbols()
wheel()
sound("chime.wav", [(587.33,.23),(783.99,.42)])
