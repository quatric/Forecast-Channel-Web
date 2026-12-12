#!/usr/bin/env python3
"""Makes the site icons from source pictures (Pillow). Run it once; the results are committed.

  make_icons.py --forecast-art SOUNDTRACK.png --forecast-cover HAFE.png --news-cover HAGE.png --sun SUN.png --news-icon NEWS.png --out source/web/site

forecast: apple-touch-icon / PWA icons / social picture from the channel's own artwork; the favicon is
          the sun sprite on a transparent background.
news:     the front cover's green panel cropped to a square for the big icons; the favicon is the
          channel's small "News" icon sprite.
"""
import argparse, os
from PIL import Image, ImageFilter


def small_icon(path):
    """The sprite trimmed to its picture and made square (transparent), for the favicon sizes."""
    img = Image.open(path).convert("RGBA")
    img = img.crop(img.getchannel("A").getbbox())
    side = max(img.size)
    out = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    out.paste(img, ((side - img.width) // 2, (side - img.height) // 2))
    return out


def social(cover_path, out_path):
    """1200 x 630 picture for link previews: the whole cover, on a blurred copy of itself."""
    cover = Image.open(cover_path).convert("RGB")
    back = cover.resize((1200, 630), Image.LANCZOS).filter(ImageFilter.GaussianBlur(40))
    front = cover.resize((round(cover.width * 630 / cover.height), 630), Image.LANCZOS)
    back.paste(front, ((1200 - front.width) // 2, 0))
    back.save(out_path)


def favicons(icon, folder):
    for size, name in [(32, "favicon-32.png"), (180, "favicon-180.png")]:
        icon.resize((size, size), Image.LANCZOS).save(os.path.join(folder, name))
    icon.resize((48, 48), Image.LANCZOS).save(os.path.join(folder, "favicon.ico"), sizes=[(16, 16), (32, 32), (48, 48)])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--forecast-art", required=True)
    ap.add_argument("--news-cover", required=True)
    ap.add_argument("--forecast-cover", required=True, help="the full cover (GameTDB coverfull) for the link preview")
    ap.add_argument("--sun", required=True, help="the sun sprite (transparent PNG): the Forecast favicon")
    ap.add_argument("--news-icon", required=True, help="the small News icon sprite (transparent PNG): the News favicon")
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    f, n = os.path.join(a.out, "forecast"), os.path.join(a.out, "news")
    os.makedirs(f, exist_ok=True); os.makedirs(n, exist_ok=True)

    art = Image.open(a.forecast_art).convert("RGB")
    for size, name in [(180, "apple-touch-icon.png"), (192, "icon-192.png"), (512, "icon-512.png")]:
        art.resize((size, size), Image.LANCZOS).save(os.path.join(f, name))
    social(a.forecast_cover, os.path.join(f, "og-image.png"))
    favicons(small_icon(a.sun), f)

    cover = Image.open(a.news_cover).convert("RGB")
    panel = cover.crop((544, 0, cover.width, cover.height))      # the green front, 480 x 680
    sq = panel.crop((0, 100, 480, 580))                          # title and world map, no logos
    for size, name in [(180, "apple-touch-icon.png"), (192, "icon-192.png"), (512, "icon-512.png")]:
        sq.resize((size, size), Image.LANCZOS).save(os.path.join(n, name))
    favicons(small_icon(a.news_icon), n)
    social(a.news_cover, os.path.join(n, "og-image.png"))


if __name__ == "__main__":
    main()
