"""Run: python -m unittest -v   (from this folder). Loopback only; keys are thrown away."""
import contextlib, datetime, http.client, io, json, pathlib, shutil, tempfile, threading, time, unittest

from cryptography.hazmat.primitives import serialization

import server

GOOD = {"hour": 1800000000 // 3600 * 3600, "kind": "image", "fmt": "png", "size": "<=512KB", "res": "<=1080p",
        "stage": "apply", "ms": 120, "ok": True, "err": "", "pv": 0, "gpu": "nvidia", "ram": 16, "os": "11",
        "app": "1.2.0.0"}
VIDEO = dict(GOOD, kind="video", fmt="mp4", stage="loaded", origin="playlist", codec="h264", fps="<=30")


def payload(**changes):
    now = int(time.time())
    base = {"schema": 1, "version": 1, "issuedAt": now - 60, "expiresAt": now + 86400,
            "rules": [{"match": {"gpuVendor": "any", "minRamGb": 0}, "params": {"verifyWaitMs": 600}}]}
    base.update(changes)
    return base


def write_key(path, key):
    path.write_bytes(key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                                       serialization.NoEncryption()))


class Temp(unittest.TestCase):
    def setUp(self):
        self.tmp = pathlib.Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp, True)


class Served(Temp):
    def start(self, per_client=1000, total=100000, max_bytes=1 << 20, profile=True, **kw):
        self.profile = self.tmp / "profile.json"
        self.store = server.RecordStore(self.tmp / "data", 90, max_bytes)
        self.srv = server.PerfServer(("127.0.0.1", 0), self.store, server.RateLimiter(per_client, total),
                                     self.profile if profile else None, **kw)
        threading.Thread(target=self.srv.serve_forever, args=(0.05,), daemon=True).start()
        self.addCleanup(self.srv.server_close)
        self.addCleanup(self.srv.shutdown)

    def request(self, method, path, body=None, headers=None, context=None):
        cls = http.client.HTTPSConnection if context else http.client.HTTPConnection
        c = cls("127.0.0.1", self.srv.server_address[1], timeout=5, **({"context": context} if context else {}))
        try:
            c.request(method, path, body, headers or {})
            r = c.getresponse()
            return r.status, dict(r.getheaders()), r.read()
        finally:
            c.close()

    def post(self, doc, content_type="application/json", **kw):
        body = doc if isinstance(doc, bytes) else json.dumps(doc).encode()
        return self.request("POST", "/v1/records", body, {"Content-Type": content_type, **kw})[0]

    def stored(self):
        return [json.loads(l) for p in sorted((self.tmp / "data").glob("*.jsonl")) for l in p.read_bytes().splitlines()]


class Records(Served):
    def test_accepts_and_stores_only_the_records(self):
        self.start()
        self.assertEqual(204, self.post({"records": [GOOD, VIDEO]}))
        self.assertEqual([GOOD, VIDEO], self.stored())

    def test_drops_bad_records_and_keeps_good_ones(self):
        self.start()
        self.assertEqual(204, self.post({"records": [dict(GOOD, path="C:/x.png"), GOOD]}))
        self.assertEqual([GOOD], self.stored())

    def test_refuses_bad_batches(self):
        self.start()
        for doc in (b"nope", b"[]", b"[" * 100000, {"records": []}, {"records": [GOOD] * 101},
                    {"records": GOOD}, {"records": [GOOD], "id": 1}, b"\xff"):
            self.assertEqual(400, self.post(doc), repr(doc)[:40])
        self.assertEqual(204, self.post({"records": [GOOD] * 100}))
        self.assertEqual(415, self.post({"records": [GOOD]}, "text/plain"))
        self.assertEqual(100, len(self.stored()))

    def test_body_limit_and_length_required(self):
        self.start()
        self.assertEqual(413, self.post(b"x" * (server.MAX_BODY + 1)))
        self.assertEqual(411, self.request("POST", "/v1/records", iter([b"{}"]))[0])
        self.assertEqual([], self.stored())

    def test_unknown_routes(self):
        self.start(base_path="/m/")
        self.assertEqual(404, self.request("GET", "/v1/profile")[0])
        self.assertEqual(404, self.request("GET", "/m/v1/records")[0])
        self.assertEqual(204, self.request("POST", "/m/v1/records", json.dumps({"records": [GOOD]}),
                                           {"Content-Type": "application/json"})[0])
        self.assertEqual(501, self.request("DELETE", "/m/v1/records")[0])

    def test_full_store_answers_503(self):
        self.start(max_bytes=10)
        self.assertEqual(503, self.post({"records": [GOOD]}))

    def test_nothing_about_the_client_is_logged_or_stored(self):
        err, out = io.StringIO(), io.StringIO()
        with contextlib.redirect_stderr(err), contextlib.redirect_stdout(out):
            self.start()
            self.post({"records": [GOOD]}, **{"User-Agent": "marker-agent", "Accept-Language": "marker-lang"})
            self.request("GET", "/nope")
            self.request("BREW", "/v1/profile")
        self.assertEqual("", err.getvalue() + out.getvalue())
        everything = b"".join(p.read_bytes() for p in self.tmp.rglob("*") if p.is_file())
        for marker in (b"127.0.0.1", b"marker"):
            self.assertNotIn(marker, everything)


class Limits(Served):
    def test_per_client_limit_returns_429(self):
        self.start(per_client=2)
        self.assertEqual([204, 204, 429], [self.post({"records": [GOOD]}) for _ in range(3)])
        self.assertEqual(429, self.request("GET", "/v1/profile")[0])

    def test_proxy_header_separates_clients(self):
        self.start(per_client=1, client_ip_header="X-Forwarded-For")
        send = lambda ip: self.post({"records": [GOOD]}, **{"X-Forwarded-For": ip})
        self.assertEqual([204, 204, 429], [send("192.0.2.1"), send("192.0.2.2"), send("junk, 192.0.2.1")])

    def test_header_ignored_unless_configured(self):
        self.start(per_client=1)
        send = lambda ip: self.post({"records": [GOOD]}, **{"X-Forwarded-For": ip})
        self.assertEqual([204, 429], [send("192.0.2.1"), send("192.0.2.2")])

    def test_refill_total_and_ipv6_grouping(self):
        now = [0.0]
        rl = server.RateLimiter(1, 3, clock=lambda: now[0])
        self.assertTrue(rl.allow("2001:db8::1"))
        self.assertFalse(rl.allow("2001:db8::2"))  # same /64
        self.assertTrue(rl.allow("192.0.2.1"))
        self.assertTrue(rl.allow("192.0.2.2"))
        self.assertFalse(rl.allow("192.0.2.3"))  # everybody's bucket is empty
        now[0] = 3600.0
        self.assertTrue(rl.allow("2001:db8::1"))

    def test_retention_removes_old_days_only(self):
        day = [datetime.date(2030, 1, 1)]
        store = server.RecordStore(self.tmp, 2, 1 << 20, today=lambda: day[0])
        (self.tmp / "keep.txt").write_text("x")
        for d in (1, 2, 3):
            day[0] = datetime.date(2030, 1, d)
            store.append([GOOD])
        store.purge()
        self.assertEqual(["keep.txt", "records-20300102.jsonl", "records-20300103.jsonl"],
                         sorted(p.name for p in self.tmp.iterdir()))

if __name__ == "__main__":
    unittest.main()
