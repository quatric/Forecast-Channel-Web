#!/usr/bin/env bash
# Builds the browser version of the News Channel and Forecast Channel (see README.md).
#
#   source/web/build.sh --news "News Channel (PAL) (WiiLink).wad" \
#                       --forecast "Forecast Channel (PAL) (WiiLink).wad" [--out DIR]
#
# Needs: emscripten (emcmake), CMake 3.24+, Ninja, and Python 3 with libWiiPy
# (set PYTHON to the interpreter that has it). Output: DIR (default: build-web
# at the repository root). Keep DIR private: it holds Nintendo's channel files.
set -euo pipefail

WEB="$(cd "$(dirname "$0")" && pwd)"
SOURCE="$(dirname "$WEB")"          # source/
ROOT="$(dirname "$SOURCE")"         # repository root (news-local data)
OUT="$ROOT/build-web"
BUILD="$ROOT/build-web-tmp"
NEWS_WAD=""
FORECAST_WAD=""
PY="${PYTHON:-python3}"

while [ $# -gt 0 ]; do
    case "$1" in
        --news) [ $# -ge 2 ] || { echo "missing value for --news" >&2; exit 2; }; NEWS_WAD="$2"; shift 2 ;;
        --forecast) [ $# -ge 2 ] || { echo "missing value for --forecast" >&2; exit 2; }; FORECAST_WAD="$2"; shift 2 ;;
        --out) [ $# -ge 2 ] || { echo "missing value for --out" >&2; exit 2; }; OUT="$2"; shift 2 ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done
if [ -z "$NEWS_WAD" ] && [ -z "$FORECAST_WAD" ]; then
    echo "usage: $0 [--news NEWS.wad] [--forecast FORECAST.wad] [--out DIR]   (at least one)" >&2
    exit 2
fi

# A failed earlier run leaves its files here, and step 4 copies everything it finds: start clean.
rm -rf "$BUILD"

echo "== 1/4 WAD contents"
args=()
[ -n "$NEWS_WAD" ] && args+=(--news "$NEWS_WAD")
[ -n "$FORECAST_WAD" ] && args+=(--forecast "$FORECAST_WAD")
"$PY" "$WEB/tools/extract_wads.py" "${args[@]}" --out "$BUILD/web-data"
# The bundled offline news and forecast files of the PAL/UK sample (same as the Windows ports).
# (optional: without them the pages need the live proxy, serve.py or deploy/Caddyfile.container)
[ -n "$NEWS_WAD" ] && [ -d "$ROOT/news/news-local" ] && cp -R "$ROOT/news/news-local" "$BUILD/web-data/news/news-local"
[ -n "$FORECAST_WAD" ] && [ -d "$ROOT/weather/news-local" ] && cp -R "$ROOT/weather/news-local" "$BUILD/web-data/forecast/news-local"

for program in news forecast; do
    if [ "$program" = news ] && [ -z "$NEWS_WAD" ]; then continue; fi
    if [ "$program" = forecast ] && [ -z "$FORECAST_WAD" ]; then continue; fi
    if [ "$program" = news ]; then target=newschannel; else target=forecastchannel; fi
    if [ ! -d "$SOURCE/$program/pc" ]; then
        echo "missing source/$program/pc: this repository does not contain the $program channel" >&2
        exit 2
    fi
    echo "== 2/4 $target (configure)"
    emcmake cmake -S "$SOURCE/$program/pc" -B "$BUILD/$program-web" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DPC_WEB_DATA="$BUILD/web-data/$program"
    echo "== 3/4 $target (build)"
    cmake --build "$BUILD/$program-web" --target "$target"
    cp "$BUILD/$program-web/$target.html" "$BUILD/$program-web/$target.js" \
       "$BUILD/$program-web/$target.wasm" "$BUILD/$program-web/$target.data" "$BUILD/"
done

echo "== 4/4 page"
mkdir -p "$OUT"
cp "$BUILD"/*channel.* "$OUT/"
cp "$WEB/sentry.js" "$WEB/vendor/sentry.browser.min.js" "$OUT/"
[ -n "$NEWS_WAD" ] && [ -n "$FORECAST_WAD" ] && cp "$WEB/index.html" "$OUT/index.html"
rm -rf "$BUILD"
echo "Built into $OUT. Serve it on your own network: python3 \"$WEB/serve.py\" \"$OUT\" 8080"
