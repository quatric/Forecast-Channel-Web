#!/usr/bin/env python3
"""Makes the site icons from source pictures (Pillow). Run it once; the results are committed.

  make_icons.py --forecast-art SOUNDTRACK.png --forecast-cover HAFE.png --news-cover HAGE.png --sun SUN.png --news-icon NEWS.png --out source/web/site

forecast: apple-touch-icon / PWA icons / social picture from the channel's own artwork; the favicon is
          the sun sprite on a transparent background.
news:     the front cover's green panel cropped to a square for the big icons; the favicon is the
          channel's small "News" icon sprite.
"""

import argparse, os
from PIL import Image


def small_icon(path):
    """The sprite trimmed to its picture and made square (transparent), for the favicon sizes."""
    img = Image.open(path).convert("RGBA")
    bbox = img.getchannel("A").getbbox()
    if bbox:
        img = img.crop(bbox)
    side = max(img.size)
    out = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    out.paste(img, ((side - img.width) // 2, (side - img.height) // 2))
    return out


def social(cover, out_path, search, frac=0.6, content=None):
    """1200 x 630 link-preview picture from a GameTDB front cover: the title (the white text found inside
    `search`) centred, at `frac` of the width, with the cover's own background carried on past the
    panel's edges so there is the same room above and below it as beside it."""
    img = Image.open(cover).convert("RGB")
    x0, y0, x1, y1 = search
    region = img.crop(search).convert("L").point(lambda v: 255 if v > 235 else 0)
    bbox = region.getbbox()
    if not bbox:
        raise ValueError(f"no bright title region found in {cover}")
    left, top, right, bottom = bbox
    left, right, top, bottom = left + x0, right + x0, top + y0, bottom + y0
    if content:  # frame more than the title (the News cover's world map sits under it)
        left, top, right, bottom = content
    cx, cy = (left + right) / 2, (top + bottom) / 2
    # the frame's width in cover pixels: the content takes `frac` of it, in both directions
    fw = int(round(max((right - left) / frac, (bottom - top) * 1200 / 630 / frac)))
    fh = int(round(fw * 630 / 1200))
    fx0, fy0 = int(round(cx - fw / 2)), int(round(cy - fh / 2))
    frame = Image.new("RGB", (fw, fh))
    px0, px1 = max(fx0, x0), min(fx0 + fw, img.width)  # the part of the frame the panel covers
    frame.paste(img.crop((px0, fy0, px1, fy0 + fh)), (px0 - fx0, 0))
    if (
        px0 > fx0
    ):  # carry the background on past the panel's edges: a column a little inside the edge (the edge itself is shaded), stretched
        frame.paste(img.crop((x0 + 10, fy0, x0 + 11, fy0 + fh)).resize((px0 - fx0, fh)), (0, 0))
    if px1 < fx0 + fw:
        frame.paste(
            img.crop((img.width - 12, fy0, img.width - 11, fy0 + fh)).resize((fx0 + fw - px1, fh)), (px1 - fx0, 0)
        )
    frame.resize((1200, 630), Image.LANCZOS).save(out_path)
    return (left, top, right, bottom)


def favicons(icon, folder):
    for size, name in [(32, "favicon-32.png"), (180, "favicon-180.png")]:
        icon.resize((size, size), Image.LANCZOS).save(os.path.join(folder, name))
    icon.resize((48, 48), Image.LANCZOS).save(os.path.join(folder, "favicon.ico"), sizes=[(16, 16), (32, 32), (48, 48)])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--forecast-art", required=True)
    ap.add_argument(
        "--forecast-cover", required=True, help="GameTDB coverfull picture of the Forecast Channel (link preview)"
    )
    ap.add_argument("--news-cover", required=True)
    ap.add_argument("--sun", required=True, help="the sun sprite (transparent PNG): the Forecast favicon")
    ap.add_argument("--news-icon", required=True, help="the small News icon sprite (transparent PNG): the News favicon")
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    f, n = os.path.join(a.out, "forecast"), os.path.join(a.out, "news")
    os.makedirs(f, exist_ok=True)
    os.makedirs(n, exist_ok=True)

    art = Image.open(a.forecast_art).convert("RGB")
    for size, name in [(180, "apple-touch-icon.png"), (192, "icon-192.png"), (512, "icon-512.png")]:
        art.resize((size, size), Image.LANCZOS).save(os.path.join(f, name))
    social(a.forecast_cover, os.path.join(f, "og-image.png"), (552, 120, 1024, 520))
    favicons(small_icon(a.sun), f)

    cover = Image.open(a.news_cover).convert("RGB")
    panel = cover.crop((544, 0, cover.width, cover.height))  # the green front, 480 x 680
    sq = panel.crop((0, 100, 480, 580))  # title and world map, no logos
    for size, name in [(180, "apple-touch-icon.png"), (192, "icon-192.png"), (512, "icon-512.png")]:
        sq.resize((size, size), Image.LANCZOS).save(os.path.join(n, name))
    favicons(small_icon(a.news_icon), n)
    social(
        a.news_cover, os.path.join(n, "og-image.png"), (552, 120, 1024, 440), frac=0.62, content=(611, 228, 948, 458)
    )  # title and world map, whole


if __name__ == "__main__":
    main()
