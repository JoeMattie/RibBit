"""Serve an extracted static site on loopback for local testing."""
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import sys


class Local(SimpleHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def do_GET(self):
        if self.headers.get("Host") != "127.0.0.1:8137":
            self.send_error(403)
            return
        super().do_GET()


if __name__ == "__main__":
    ThreadingHTTPServer.request_queue_size = 128
    handler = partial(Local, directory=sys.argv[1])
    with ThreadingHTTPServer(("127.0.0.1", 8137), handler) as server:
        server.serve_forever()
