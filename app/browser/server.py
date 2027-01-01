"""Serve the trial and the local Mac font without copying it into the build."""
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import sys


class Local(SimpleHTTPRequestHandler):
    def do_GET(self):
        if self.headers.get("Host") != "127.0.0.1:8137":
            self.send_error(403)
            return
        if self.path != "/font.ttc":
            return super().do_GET()
        if self.headers.get("Sec-Fetch-Site") != "same-origin":
            self.send_error(403)
            return
        font = Path("/System/Library/Fonts/HelveticaNeue.ttc").read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", "font/collection")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(font)))
        self.end_headers()
        self.wfile.write(font)


if __name__ == "__main__":
    handler = partial(Local, directory=sys.argv[1])
    with ThreadingHTTPServer(("127.0.0.1", 8137), handler) as server:
        server.serve_forever()
