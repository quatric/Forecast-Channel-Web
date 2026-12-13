#!/usr/bin/env python3
"""Writes the time zone -> country table that region.js uses to find where the browser is.

   python3 tools/make_tz.py > tz-table.txt     (then paste it between the TZ markers in region.js)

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

by_cc = {}
for zone, cc in sorted(zone_cc.items()):
    if cc in served and "/" in zone:
        by_cc.setdefault(cc, []).append(zone)
rows = ['    %s: "%s"' % (cc, " ".join(zones)) for cc, zones in sorted(by_cc.items())]
sys.stdout.write("{\n" + ",\n".join(rows) + "\n  }")
