#!/usr/bin/env python3
"""Servidor HTTP local (so 127.0.0.1) para o Construct 2: precisa de http:// para XHR/audio ogg."""
import functools, http.server, os, socketserver, sys
import threading, time
root = sys.argv[1]
port = int(sys.argv[2]) if len(sys.argv) > 2 else 8765


class H(http.server.SimpleHTTPRequestHandler):
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map, '.ogg': 'audio/ogg', '.js': 'text/javascript', '.json': 'application/json'}

    def end_headers(self):
        self.send_header('Cache-Control', 'max-age=86400')
        super().end_headers()

    def log_message(self, *a):
        pass


class S(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True
    allow_reuse_address = True


def _watch(ppid=os.getppid()):
    while os.getppid() == ppid:
        time.sleep(1)
    os._exit(0)


threading.Thread(target=_watch, daemon=True).start()
S(('127.0.0.1', port), functools.partial(H, directory=root)).serve_forever()
