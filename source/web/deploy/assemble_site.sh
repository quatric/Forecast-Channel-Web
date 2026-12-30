#!/usr/bin/env bash
# Puts one site together: assemble_site.sh forecast|news BUILD_DIR OUT_DIR
#   BUILD_DIR holds forecastchannel.* / newschannel.* (build.sh output); the site files and icons come from web/site/.
set -euo pipefail
if [ $# -ne 3 ]; then
    echo "usage: $0 forecast|news BUILD_DIR OUT_DIR" >&2
    exit 2
fi
site="$1"; build="$2"; out="$3"
case "$site" in
    forecast|news) ;;
    *) echo "unknown site: $site (expected forecast or news)" >&2; exit 2 ;;
esac
here="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$out"
cp "$build/${site}channel".{html,js,wasm,data} "$out/"
# Error reporting (Sentry): the loader and the SDK file it loads, both from this repo.
cp "$here/sentry.js" "$here/vendor/sentry.browser.min.js" "$out/"
for f in _headers robots.txt sitemap.xml llms.txt manifest.webmanifest apple-touch-icon.png icon-192.png icon-512.png \
         og-image.png favicon-32.png favicon.ico; do
    [ -f "$here/site/$site/$f" ] && cp "$here/site/$site/$f" "$out/"
done
# The Rodin font of the on-screen controls (web/fonts/, not in git); the page falls back to the system font without it.
cp "$here"/fonts/*.woff2 "$out/" 2>/dev/null || echo "warning: no font files in web/fonts" >&2
# Cloudflare gives .js files a four-hour browser cache whatever the server says, and the script and the wasm are built
# together: a phone with yesterday's script and today's wasm does not start. A hash in the script's address fixes that.
hash="$(shasum "$out/${site}channel.js" | cut -c1-10)"
perl -pi -e "s/src=([\"']?)${site}channel\.js\1([ >])/src=\$1${site}channel.js?v=$hash\$1\$2/" "$out/${site}channel.html"
grep -q "${site}channel.js?v=$hash" "$out/${site}channel.html"
