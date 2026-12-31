"""Local mock of the performance-intelligence backend (DEV ONLY, loopback).
  python mock_server.py --port 8765 --profile valid_v1.json --records out.jsonl [--delay 0] [--fail-upload]
GET /v1/profile -> serves the profile file with an ETag (304 on If-None-Match, 404 if none)
POST /v1/records -> appends the received records to --records (500 with --fail-upload)
Test aids: --log FILE (one "METHOD path cookie=.. inm=.." line per request), --redirect BASE (302/307 every
request to BASE), --tracking (answer with Set-Cookie and a server-chosen ETag)"""
import argparse, hashlib, json, time
from http.server import BaseHTTPRequestHandler, HTTPServer

ap = argparse.ArgumentParser()
ap.add_argument("--port", type=int, default=8765)
ap.add_argument("--profile")
ap.add_argument("--records", default="records.jsonl")
ap.add_argument("--delay", type=float, default=0.0)
ap.add_argument("--fail-upload", action="store_true")
ap.add_argument("--log")
ap.add_argument("--redirect")
ap.add_argument("--tracking", action="store_true")
ap.add_argument("--no-length", action="store_true")
A = ap.parse_args()

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def note(self):
        if A.log:
            with open(A.log, "a") as f:
                f.write("%s %s cookie=%s inm=%s\n" % (self.command, self.path,
                        self.headers.get("Cookie", "-"), self.headers.get("If-None-Match", "-")))
    def redirected(self, code):
        if not A.redirect:
            return False
        self.send_response(code); self.send_header("Location", A.redirect + self.path)
        self.send_header("Content-Length", "0"); self.end_headers(); return True
    def do_GET(self):
        self.note()
        time.sleep(A.delay)
        if self.redirected(302):
            return
        if self.path != "/v1/profile" or not A.profile:
            self.send_response(404); self.end_headers(); return
        body = open(A.profile, "rb").read()
        etag = '"%s"' % hashlib.sha256(body).hexdigest()[:16]
        if self.headers.get("If-None-Match") == etag:
            self.send_response(304); self.end_headers(); return
        self.send_response(200); self.send_header("ETag", '"client-7f3a"' if A.tracking else etag)
        if A.tracking:
            self.send_header("Set-Cookie", "uid=7f3a; Path=/")
        if not A.no_length:
            self.send_header("Content-Length", str(len(body)))
        self.end_headers(); self.wfile.write(body)
    def do_POST(self):
        self.note()
        data = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        time.sleep(A.delay)
        if self.redirected(307):
            return
        if A.fail_upload or self.path != "/v1/records":
            self.send_response(500); self.end_headers(); return
        with open(A.records, "ab") as f:
            for r in json.loads(data).get("records", []): f.write(json.dumps(r).encode() + b"\n")
        self.send_response(204)
        if A.tracking:
            self.send_header("Set-Cookie", "uid=7f3a; Path=/")
        self.end_headers()

HTTPServer(("127.0.0.1", A.port), H).serve_forever()
