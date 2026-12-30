#!/usr/bin/env python3
"""Writes the country outlines that region.js uses to name the country of a position (BORDERS).

   python3 -I tools/make_borders.py ne_110m_admin_0_countries.geojson > borders.txt

The input is Natural Earth's 1:110m countries file (public domain, naturalearthdata.com). Every country is kept (Northern Cyprus and Somaliland with Cyprus and Somalia),
served or not, so that a position over a neighbour is that neighbour's and not the nearest served city's. The
outer rings only, at 0.01 degree, each as the first point and then steps, in base 36; countries are written
smallest area first so that an enclave (Lesotho) wins over what surrounds it.
"""

import json
import sys

STEP = 100  # per degree


def base36(n):
    digits = "0123456789abcdefghijklmnopqrstuvwxyz"
    sign, n = ("-" if n < 0 else ""), abs(n)
    out = ""
    while True:
        n, r = divmod(n, 36)
        out = digits[r] + out
        if n == 0:
            return sign + out


def area(ring):
    return abs(sum(x0 * y1 - x1 * y0 for (x0, y0), (x1, y1) in zip(ring, ring[1:] + ring[:1]))) / 2


def encode(ring):
    pts = []
    for x, y in ring:
        p = (round(x * STEP), round(y * STEP))
        if not pts or p != pts[-1]:
            pts.append(p)
    if len(pts) > 1 and pts[0] == pts[-1]:
        pts.pop()
    if len(pts) < 3:
        return None
    out, px, py = [], 0, 0
    for x, y in pts:
        out.append(base36(x - px))
        out.append(base36(y - py))
        px, py = x, y
    return ",".join(out)


rows = []
with open(sys.argv[1], encoding="utf-8") as fh:
    data = json.load(fh)
for f in data["features"]:
    p = f["properties"]
    cc = p.get("ISO_A2")
    if cc in (None, "-99") or "-" in cc:  # "CN-TW" is Taiwan: its other code is TW
        cc = p.get("ISO_A2_EH")
    cc = {"N. Cyprus": "CY", "Somaliland": "SO"}.get(p.get("NAME"), cc)  # one country in the Wii's list
    if cc in (None, "-99"):
        sys.stderr.write("no code: %s\n" % p.get("NAME"))
        continue
    g = f["geometry"]
    polys = g["coordinates"] if g["type"] == "MultiPolygon" else [g["coordinates"]]
    for poly in polys:
        ring = poly[0]
        text = encode(ring)
        code = cc
        if cc == "FR" and sum(x for x, _ in ring) / len(ring) < -40:  # French Guiana, drawn as part of France
            code = "GF"
        if text:
            rows.append((area(ring), code, text))
rows.sort()
sys.stdout.write('"' + ";".join("%s:%s" % (cc, text) for _, cc, text in rows) + '"')
