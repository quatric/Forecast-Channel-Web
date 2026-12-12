#!/usr/bin/env python3
###
# Writes the files the web build needs from the two PAL WiiLink WADs.
#
#   python3 tools/extract_wads.py --news "News Channel (PAL) (WiiLink).wad" \
#       --forecast "Forecast Channel (PAL) (WiiLink).wad" --out ../build/web-data
#
# Output (per program, preloaded into the page by build.sh):
#   <out>/news/contents/NN.app      run-time contents 00..11 (U8 archives etc.)
#   <out>/news/sys/main.dol         the channel's DOL (data tables, read at start)
#   <out>/forecast/contents/NN.app  run-time contents 00..11
#
# Every file is checked against its SHA-1 (the same bytes the native port
# ships under orig/). Needs libWiiPy (pip install libWiiPy) for WAD decryption.
# Nothing is written into the repository, and the output is not for publishing:
# the contents are Nintendo's.
###

import argparse
import hashlib
import sys
from pathlib import Path

# Title IDs of the PAL WADs and the expected SHA-1 of each file.
PROGRAMS = {
    "news": {
        "title": "0001000248414750",  # HAGP v7
        "files": {
            1: ("sys/main.dol", "b738731413a52ece2487193da0ccce947ebededd"),
            0: ("contents/00.app", "cc6e9ac2984d509d933906f03ad8a55365b76866"),
            2: ("contents/02.app", "f5dd17b3200dd4d6be2b25b577c99e5f941b7324"),
            3: ("contents/03.app", "32b339cbbb507d502779259a7866995d030b1d88"),
            4: ("contents/04.app", "a097c92839270470aaa51396b758ff65b2d1aedc"),
            5: ("contents/05.app", "310a965fb2ea8068f3cc0806b51689d721cae6e6"),
            6: ("contents/06.app", "3644384b0cfc920ef620120e8721bf53c85bda27"),
            7: ("contents/07.app", "4fad97fd4a288c47e0587f3bbd292379f8709eb9"),
            8: ("contents/08.app", "9f43cba39269655819f49e9e47dae734ffc03ec7"),
            9: ("contents/09.app", "331c506e42fd626ee18b8b81bc481bb453753e1a"),
            10: ("contents/10.app", "55eb8685f1524636531c4afaca022e324007bda6"),
            11: ("contents/11.app", "33ac4d5a49137e8730ea463a4c83626cf2809f4a"),
        },
    },
    "forecast": {
        "title": "0001000248414650",  # HAFP v7
        "files": {
            0: ("contents/00.app", "5de84d8df0bb21a2db037476b6ddcaa477e6145b"),
            2: ("contents/02.app", "f5dd17b3200dd4d6be2b25b577c99e5f941b7324"),
            3: ("contents/03.app", "32b339cbbb507d502779259a7866995d030b1d88"),
            4: ("contents/04.app", "3f06fa01562e3c3452bafc19faba7c24fd336c64"),
            5: ("contents/05.app", "7473a9836e6fcb8135d8d97dab3cf2745a883f6c"),
            6: ("contents/06.app", "3644384b0cfc920ef620120e8721bf53c85bda27"),
            7: ("contents/07.app", "4fad97fd4a288c47e0587f3bbd292379f8709eb9"),
            8: ("contents/08.app", "9f43cba39269655819f49e9e47dae734ffc03ec7"),
            9: ("contents/09.app", "e9b051e1b4b8282a8384e88ebd3fa90fa0fe124f"),
            10: ("contents/10.app", "985491f51a7b1af20b4f70c48ec46040a094507b"),
            11: ("contents/11.app", "33ac4d5a49137e8730ea463a4c83626cf2809f4a"),
        },
    },
}


def extract(program: str, wad: Path, out: Path) -> None:
    import libWiiPy

    spec = PROGRAMS[program]
    title = libWiiPy.title.Title()
    title.load_wad(wad.read_bytes())
    title_id = title.tmd.title_id
    if isinstance(title_id, int):
        title_id = f"{title_id:016x}"
    if title_id.lower() != spec["title"]:
        sys.exit(f"{wad.name}: title {title_id}, expected {spec['title']} ({program})")
    present = {record.index for record in title.tmd.content_records}
    for index, (path, sha1) in sorted(spec["files"].items()):
        if index not in present:
            sys.exit(f"{wad.name}: content {index} is missing")
        data = title.get_content_by_index(index)
        digest = hashlib.sha1(data).hexdigest()
        if digest != sha1:
            sys.exit(f"{wad.name}: content {index} hash {digest}, expected {sha1}")
        target = out / program / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
        print(f"wrote {target} ({len(data)} bytes)")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--news", type=Path, help="News Channel (PAL) WAD")
    parser.add_argument("--forecast", type=Path, help="Forecast Channel (PAL) WAD")
    parser.add_argument("--out", type=Path, required=True, help="output folder")
    args = parser.parse_args()
    try:
        import libWiiPy  # noqa: F401
    except ImportError:
        sys.exit("libWiiPy is required: pip install libWiiPy")
    if args.news is None and args.forecast is None:
        parser.error("give --news, --forecast or both")
    if args.news is not None:
        extract("news", args.news, args.out)
    if args.forecast is not None:
        extract("forecast", args.forecast, args.out)


if __name__ == "__main__":
    main()
