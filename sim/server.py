#!/usr/bin/env python3
"""Show the emulated sign in a browser."""
import json
import pathlib
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PAGE = pathlib.Path(__file__).with_name("index.html")
PORT = 8000
CONVERTER = pathlib.Path(sys.argv[1]).with_name("picture")
sending = threading.Lock()
frame = {"brightness": 0, "pixels": "0" * 856 * 6, "report": ""}
sign = subprocess.Popen([sys.argv[1]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)


def listen():
    for line in sign.stdout:
        if line.startswith("F "):
            _, brightness, pixels = line.split()
            frame.update(brightness=int(brightness), pixels=pixels)
        elif line.startswith("R "):
            frame["report"] = line[2:].strip()


def send(lines):
    with sending:
        for line in lines:
            sign.stdin.write(line + "\n")
        sign.stdin.flush()


class Handler(BaseHTTPRequestHandler):
    def reply(self, kind, body):
        self.send_response(200)
        self.send_header("Content-Type", kind)
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/frame":
            self.reply("application/json", json.dumps(frame).encode())
        else:
            self.reply("text/html; charset=utf-8", PAGE.read_bytes())

    def do_POST(self):
        # refuse other websites open in the same browser
        origin = self.headers.get("Origin")
        if origin and origin != "http://" + self.headers.get("Host", ""):
            self.send_error(403)
            return
        body = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode("utf-8", "replace")
        if self.path == "/picture":  # converted as the WiFi module would
            result = subprocess.run([CONVERTER, "0"], input=body, capture_output=True, text=True)
            if result.returncode:
                self.reply("text/plain", result.stderr.encode())
                return
            send(result.stdout.splitlines() + ["S20"])
        else:
            send([body.replace("\n", " ")])
        self.reply("text/plain", b"")

    def log_message(self, *args):
        pass


threading.Thread(target=listen, daemon=True).start()
# listens on all interfaces, so it can be used from other computers
server = ThreadingHTTPServer(("0.0.0.0", PORT), Handler)
print(f"Sign emulator on port {PORT}, e.g. http://localhost:{PORT}/ - Ctrl+C to stop")
try:
    server.serve_forever()
except KeyboardInterrupt:
    pass
finally:
    sign.terminate()
