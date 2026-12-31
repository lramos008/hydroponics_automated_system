"""Sirve el dashboard a la red sin que el navegador guarde copias viejas."""
import functools
import http.server
import pathlib


class Handler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        super().end_headers()


handler = functools.partial(Handler, directory=str(pathlib.Path(__file__).resolve().parent))
http.server.ThreadingHTTPServer(("0.0.0.0", 8766), handler).serve_forever()
