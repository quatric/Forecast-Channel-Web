#!/usr/bin/env bash
# Puts one site together: assemble_site.sh forecast|news BUILD_DIR OUT_DIR
#   BUILD_DIR holds forecastchannel.* / newschannel.* (build.sh output); the site files and icons come from web/site/.
set -euo pipefail
site="$1"; build="$2"; out="$3"
here="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$out"
cp "$build/${site}channel".{html,js,wasm,data} "$out/"
# Error reporting (Sentry): the loader and the SDK file it loads, both from this repo.
cp "$here/sentry.js" "$here/vendor/sentry.browser.min.js" "$out/"
for f in robots.txt sitemap.xml llms.txt manifest.webmanifest apple-touch-icon.png icon-192.png icon-512.png \
         og-image.png favicon-32.png favicon.ico; do
    cp "$here/site/$site/$f" "$out/"
done
# The Rodin font of the on-screen controls (web/fonts/, not in git); the page falls back to the system font without it.
cp "$here"/fonts/*.woff2 "$out/" 2>/dev/null || echo "warning: no font files in web/fonts" >&2
# Cloudflare gives .js files a four-hour browser cache whatever the server says, and the script and the wasm are built
# together: a phone with yesterday's script and today's wasm does not start. A hash in the script's address fixes that.
hash="$(shasum "$out/${site}channel.js" | cut -c1-10)"
perl -pi -e "s/src=${site}channel\.js>/src=${site}channel.js?v=$hash>/" "$out/${site}channel.html"
grep -q "${site}channel.js?v=$hash" "$out/${site}channel.html"
