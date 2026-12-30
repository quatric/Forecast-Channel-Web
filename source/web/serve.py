#!/usr/bin/env python3
"""Serves the web build with the headers browsers need for threads (SharedArrayBuffer).

   python3 web/serve.py build/web [port]     then open http://<this-mac-address>:8080/

Use it on your own network only: the page contains Nintendo's channel files.
"""

import functools
import http.server
import posixpath
import sys
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path


# The mirrors send no CORS header, so the page asks this server and it forwards.
# (Only these two upstream hosts, only GET, only the path after the prefix.)
PROXIES = {
    "/proxy/news/": "http://news.wiilink.ca/",
    "/proxy/forecast/": "http://fore.wiilink24.com/",
}
MAX_PROXY_BYTES = 16 * 1024 * 1024  # 16 MiB cap on upstream responses


class _SameHostRedirectHandler(urllib.request.HTTPRedirectHandler):
    """Only allow redirects that stay on the same upstream host over http/https."""

    def __init__(self, allowed_host: str) -> None:
        self._allowed_host = allowed_host.lower()

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        parsed = urllib.parse.urlsplit(newurl)
        if parsed.scheme not in ("http", "https") or (parsed.hostname or "").lower() != self._allowed_host:
            raise urllib.error.HTTPError(newurl, 502, "Disallowed redirect target", headers, fp)
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def _sanitize_proxy_path(raw_path: str) -> str | None:
    """Validate and normalize the path portion forwarded to an upstream mirror."""
    decoded = urllib.parse.unquote(raw_path)
    if "\x00" in decoded or "\r" in decoded or "\n" in decoded or "\\" in decoded or "@" in decoded:
        return None
    if ".." in decoded.split("/"):
        return None
    normalized = posixpath.normpath("/" + decoded).lstrip("/")
    if normalized == ".":
        return None
    return urllib.parse.quote(normalized, safe="/-_.~")


class Handler(http.server.SimpleHTTPRequestHandler):
    def do_GET(self):
        split = urllib.parse.urlsplit(self.path)
        if split.path.startswith("//"):
            self.send_error(400)
            return
        for prefix, upstream in PROXIES.items():
            if split.path.startswith(prefix):
                rel = _sanitize_proxy_path(split.path[len(prefix) :])
                if rel is None:
                    self.send_error(400)
                    return
                return self.forward(upstream, rel)
        return super().do_GET()

    def forward(self, upstream, rel_path):
        url = upstream + rel_path
        parsed = urllib.parse.urlsplit(upstream)
        allowed_host = parsed.hostname or ""
        opener = urllib.request.build_opener(_SameHostRedirectHandler(allowed_host))
        req = urllib.request.Request(url, method="GET")
        try:
            with opener.open(req, timeout=20) as r:
                body = r.read(MAX_PROXY_BYTES + 1)
                if len(body) > MAX_PROXY_BYTES:
                    self.send_error(502, "Upstream response too large")
                    return
                code = r.status
        except urllib.error.HTTPError as e:
            body, code = b"", e.code
        except Exception:
            body, code = b"", 502
        self.send_response(code)
        self.send_header("Content-Type", "application/octet-stream")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        try:
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            pass

    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        self.send_header("Cross-Origin-Resource-Policy", "same-origin")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Referrer-Policy", "strict-origin-when-cross-origin")
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()

    def guess_type(self, path):
        p = str(path).lower()
        if p.endswith(".wasm"):
            return "application/wasm"
        if p.endswith(".webmanifest"):
            return "application/manifest+json"
        return super().guess_type(path)


class ReusableThreadingHTTPServer(http.server.ThreadingHTTPServer):
    allow_reuse_address = True


if __name__ == "__main__":
    root = Path(sys.argv[1] if len(sys.argv) > 1 else "build/web").resolve()
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 8080
    if not (1 <= port <= 65535):
        sys.exit(f"invalid port: {port}")
    handler = functools.partial(Handler, directory=str(root))
    with ReusableThreadingHTTPServer(("0.0.0.0", port), handler) as httpd:
        print(f"serving {root} on port {port}")
        httpd.serve_forever()
