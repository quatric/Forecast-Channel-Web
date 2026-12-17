#!/usr/bin/env python3
"""Writes the time zone -> country table that region.js uses to find where the browser is.

   python3 tools/make_tz.py > zones.txt        the ZONES table (time zone -> country)
   python3 tools/make_tz.py points > points.txt   the POINTS string (a city per time zone, to find the nearest one)

Zones come from the system's zone.tab, and the old names (links) from tzdata.zi. Only countries that
region.js can serve (its NUMBER table) are kept.
"""

import re
import sys
from pathlib import Path

ZONEINFO = Path("/usr/share/zoneinfo")
js = Path(__file__).resolve().parent.parent / "region.js"
served = set(re.findall(r"\b([A-Z]{2}): \d+", re.search(r"var NUMBER = \{(.*?)\};", js.read_text(), re.S).group(1)))

zone_cc = {}
for line in (ZONEINFO / "zone.tab").read_text().splitlines():
    if line and not line.startswith("#"):
        cc, _, zone = line.split("\t")[:3]
        zone_cc[zone] = cc
for line in (ZONEINFO / "tzdata.zi").read_text().splitlines():
    if line.startswith("L "):
        _, target, alias = line.split()
        if target in zone_cc and alias not in zone_cc:
            zone_cc[alias] = zone_cc[target]


def point(text):
    m = re.match(r"([+-])(\d{2})(\d{2})(\d{2})?([+-])(\d{3})(\d{2})(\d{2})?$", text)
    lat = int(m.group(2)) + int(m.group(3)) / 60 + int(m.group(4) or 0) / 3600
    lon = int(m.group(6)) + int(m.group(7)) / 60 + int(m.group(8) or 0) / 3600
    return (-lat if m.group(1) == "-" else lat), (-lon if m.group(5) == "-" else lon)


if len(sys.argv) > 1 and sys.argv[1] == "points":
    out = []
    for line in (ZONEINFO / "zone.tab").read_text().splitlines():
        if line and not line.startswith("#"):
            cc, coords, _ = line.split("\t")[:3]
            if cc in served:
                lat, lon = point(coords)
                out.append("%s %.2f %.2f" % (cc, lat, lon))
    sys.stdout.write('"' + ";".join(out) + '"')
    sys.exit(0)

by_cc = {}
for zone, cc in sorted(zone_cc.items()):
    if cc in served and "/" in zone:
        by_cc.setdefault(cc, []).append(zone)
rows = ['    %s: "%s"' % (cc, " ".join(zones)) for cc, zones in sorted(by_cc.items())]
sys.stdout.write("{\n" + ",\n".join(rows) + "\n  }")
