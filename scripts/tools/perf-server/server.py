#!/usr/bin/env python3
"""Reference server for Motiva performance telemetry (stdlib only).

  POST <base>/v1/records   store allowlisted records
  GET  <base>/v1/profile   serve a pre-signed profile file (no private key needed)

Client addresses and request headers are never logged or written to disk.
The rate limiter keeps a salted hash of the address in memory only."""
import argparse, ipaddress, json, socket, ssl, sys, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from storage import RateLimiter, RecordStore, etag_of, read_profile
from validation import MAX_BATCH, valid_record

MAX_BODY = 128 * 1024
DRAIN_LIMIT = 1024 * 1024
MAX_CONNECTIONS = 64
IO_TIMEOUT = 10
CONNECTION_DEADLINE = 30


class Handler(BaseHTTPRequestHandler):
    server_version, sys_version = "perf", ""
    timeout = IO_TIMEOUT

    def log_message(self, *args):
        pass  # the default writes the client address to stderr

    def reply(self, status, body=b"", headers=()):
        self.send_response(status)
        for name, value in headers:
            self.send_header(name, value)
        if status not in (204, 304):
            self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def client_address_for_limit(self):
        peer = self.client_address[0]
        name = self.server.client_ip_header
        if name and ipaddress.ip_address(peer.split("%")[0]).is_loopback:  # only believe our own proxy
            value = (self.headers.get_all(name) or [""])[-1].split(",")[-1].strip()
            try:
                ipaddress.ip_address(value)
                return value
            except ValueError:
                pass
        return peer

    def route(self, method):
        """Common checks. Returns False after sending the refusal."""
        wanted = {"GET": "/v1/profile", "POST": "/v1/records"}[method]
        if self.path != self.server.base_path + wanted:
            self.reply(404)
        elif not self.server.limiter.allow(self.client_address_for_limit()):
            self.reply(429, headers=[("Retry-After", "600")])
        else:
            return True
        return False

    def do_GET(self):
        if not self.route("GET"):
            return
        body = read_profile(self.server.profile_path)
        if body is None:
            self.reply(404)
        elif self.headers.get("If-None-Match") == etag_of(body):
            self.reply(304)
        else:
            self.reply(200, body, [("Content-Type", "application/json")])

    def do_POST(self):
        declared = self.headers.get("Content-Length", "")
        if not (declared.isascii() and declared.isdigit() and len(declared) < 12) or self.headers.get("Transfer-Encoding"):
            self.reply(411)
            return
        length = int(declared)
        if length > MAX_BODY:
            self.reply(413)
            self.drain(min(length, DRAIN_LIMIT))  # closing with unread data can reset before the reply arrives
            return
        body = self.rfile.read(length)  # read first, so refusals are not lost to a reset
        if not self.route("POST"):
            return
        if self.headers.get_content_type() != "application/json":
            self.reply(415)
            return
        try:
            doc = json.loads(body.decode("utf-8"))
            records = doc["records"]
            if set(doc) != {"records"} or not isinstance(records, list) or not 1 <= len(records) <= MAX_BATCH:
                raise ValueError
        except (ValueError, KeyError, TypeError, RecursionError):
            self.reply(400)
            return
        good = [r for r in records if valid_record(r)]
        # Bad records are dropped, not refused: the client would resend the same batch forever.
        if good and not self.server.store.append(good):
            self.reply(503)
            return
        self.reply(204)

    def drain(self, remaining):
        while remaining > 0:
            chunk = self.rfile.read(min(remaining, 65536))
            if not chunk:
                return
            remaining -= len(chunk)


class PerfServer(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self, address, store, limiter, profile_path=None, base_path="", client_ip_header=None, tls=None):
        if ":" in address[0]:
            self.address_family = socket.AF_INET6
        self.store, self.limiter, self.profile_path = store, limiter, profile_path
        self.base_path, self.client_ip_header, self.tls = base_path.rstrip("/"), client_ip_header, tls
        self.slots = threading.BoundedSemaphore(MAX_CONNECTIONS)
        super().__init__(address, Handler)

    def process_request(self, request, client_address):
        if not self.slots.acquire(blocking=False):
            self.shutdown_request(request)
            return
        super().process_request(request, client_address)

    def process_request_thread(self, request, client_address):
        try:
            request.settimeout(IO_TIMEOUT)
            if self.tls:  # handshake here, not in the accept loop
                request = self.tls.wrap_socket(request, server_side=True)
            # Bounds slow-drip requests that never trip the per-read timeout.
            guard = threading.Timer(CONNECTION_DEADLINE, self.shutdown_request, (request,))
            guard.daemon = True
            guard.start()
            try:
                self.finish_request(request, client_address)
            finally:
                guard.cancel()
        except Exception:
            self.handle_error(request, client_address)
        finally:
            self.shutdown_request(request)
            self.slots.release()

    def handle_error(self, request, client_address):
        kind = sys.exc_info()[0]
        if kind and not issubclass(kind, (ConnectionError, TimeoutError, ssl.SSLError)):
            sys.stderr.write("request failed: %s\n" % kind.__name__)  # type only: no address, no data


def parse_args(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=8787)
    ap.add_argument("--data-dir", required=True, help="where records are stored")
    ap.add_argument("--profile", help="signed profile envelope from sign_profile.py")
    ap.add_argument("--base-path", default="", help="URL prefix, e.g. /motiva")
    ap.add_argument("--cert", help="TLS certificate chain (PEM)")
    ap.add_argument("--key", help="TLS private key (PEM); unrelated to the profile signing key")
    ap.add_argument("--allow-plain-http", action="store_true", help="plain HTTP on a non-loopback address")
    ap.add_argument("--client-ip-header", help="e.g. X-Forwarded-For; used only for requests from loopback")
    ap.add_argument("--retention-days", type=int, default=90)
    ap.add_argument("--max-store-mb", type=int, default=512)
    ap.add_argument("--rate-per-hour", type=int, default=60, help="requests per client address")
    ap.add_argument("--total-rate-per-hour", type=int, default=100000, help="requests from everybody")
    a = ap.parse_args(argv)
    if bool(a.cert) != bool(a.key):
        ap.error("--cert and --key go together")
    if not a.cert and not a.allow_plain_http and a.host not in ("127.0.0.1", "::1", "localhost"):
        ap.error("plain HTTP is for loopback behind a proxy; use --cert/--key")
    if min(a.retention_days, a.max_store_mb, a.rate_per_hour, a.total_rate_per_hour) < 1:
        ap.error("limits must be at least 1")
    if a.base_path and not a.base_path.startswith("/"):
        ap.error("--base-path starts with /")
    return a


def main(argv=None):
    a = parse_args(argv)
    tls = None
    if a.cert:
        tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.minimum_version = ssl.TLSVersion.TLSv1_2
        tls.load_cert_chain(a.cert, a.key)
    store = RecordStore(a.data_dir, a.retention_days, a.max_store_mb * 1024 * 1024)

    def purge_hourly():
        while True:
            time.sleep(3600)
            try:
                store.purge()
            except OSError as e:
                sys.stderr.write("purge failed: %s\n" % type(e).__name__)

    threading.Thread(target=purge_hourly, daemon=True).start()
    server = PerfServer((a.host, a.port), store, RateLimiter(a.rate_per_hour, a.total_rate_per_hour),
                        a.profile, a.base_path, a.client_ip_header, tls)
    print("listening on port %d (%s)" % (server.server_address[1], "https" if tls else "http"), flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
