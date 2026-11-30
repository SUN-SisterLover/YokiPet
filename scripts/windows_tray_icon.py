"""Make the Windows notification-area portrait from the app's transparent artwork."""
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw


def write_tray_portrait(assets):
    with Image.open(assets / "windows-icon.png") as source:
        art = source.convert("RGBA")
    # Square close-up of the face and flower on the original 607-unit canvas.
    box = (134, 176, 434, 476)
    box = tuple(round(n * extent / 607) for n, extent in zip(box, art.size * 2))
    portrait = art.crop(box)
    mask = Image.new("L", portrait.size)
    w, h = portrait.size
    ImageDraw.Draw(mask).ellipse((0, 0, w - 1, h - 1), fill=255)
    portrait.putalpha(ImageChops.multiply(portrait.getchannel("A"), mask))
    portrait.resize((48, 48), Image.Resampling.LANCZOS).save(assets / "windows-tray.png")


if __name__ == "__main__":
    write_tray_portrait(Path(__file__).resolve().parents[1] / "resources" / "assets")
