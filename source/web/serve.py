#!/usr/bin/env python3
"""Serves the web build with the headers browsers need for threads (SharedArrayBuffer).

   python3 web/serve.py build/web [port]     then open http://<this-mac-address>:8080/

Use it on your own network only: the page contains Nintendo's channel files.
"""

import functools
import http.server
import sys
import urllib.error
import urllib.request
from pathlib import Path


# The mirrors send no CORS header, so the page asks this server and it forwards.
# (Only these two upstream hosts, only GET, only the path after the prefix.)
PROXIES = {
    "/proxy/news/": "http://news.wiilink.ca/",
    "/proxy/forecast/": "http://fore.wiilink24.com/",
}


class Handler(http.server.SimpleHTTPRequestHandler):
    def do_GET(self):
        for prefix, upstream in PROXIES.items():
            if self.path.startswith(prefix):
                return self.forward(upstream + self.path[len(prefix) :])
        return super().do_GET()

    def forward(self, url):
        if ".." in url or "@" in url:
            self.send_error(400)
            return
        try:
            with urllib.request.urlopen(url, timeout=20) as r:
                body, code = r.read(), r.status
        except urllib.error.HTTPError as e:
            body, code = b"", e.code
        except Exception:
            body, code = b"", 502
        self.send_response(code)
        self.send_header("Content-Type", "application/octet-stream")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        self.send_header("Cross-Origin-Resource-Policy", "same-origin")
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()

    def guess_type(self, path):
        if str(path).endswith(".wasm"):
            return "application/wasm"
        return super().guess_type(path)


if __name__ == "__main__":
    root = Path(sys.argv[1] if len(sys.argv) > 1 else "build/web").resolve()
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 8080
    handler = functools.partial(Handler, directory=str(root))
    with http.server.ThreadingHTTPServer(("0.0.0.0", port), handler) as httpd:
        print(f"serving {root} on port {port}")
        httpd.serve_forever()
