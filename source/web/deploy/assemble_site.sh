#!/usr/bin/env bash
# Puts one site together: assemble_site.sh forecast|news BUILD_DIR OUT_DIR
#   BUILD_DIR holds forecastchannel.* / newschannel.* (build.sh output); the site files and icons come from web/site/.
set -euo pipefail
site="$1"; build="$2"; out="$3"
here="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$out"
cp "$build/${site}channel".{html,js,wasm,data} "$out/"
for f in robots.txt sitemap.xml llms.txt manifest.webmanifest apple-touch-icon.png icon-192.png icon-512.png \
         og-image.png favicon-32.png favicon.ico; do
    cp "$here/site/$site/$f" "$out/"
done
