"""Rate limiter, record storage with expiry, and the signed profile file."""
import datetime, hashlib, hmac, ipaddress, json, os, pathlib, secrets, threading, time

from validation import MAX_ENVELOPE_BYTES


class RateLimiter:
    """Token bucket per client and one for everybody; nothing is persisted."""

    def __init__(self, per_client, total, clock=time.monotonic, max_clients=100000):
        self.per_client, self.total, self.clock, self.max_clients = per_client, total, clock, max_clients
        self.salt = secrets.token_bytes(32)
        self.clients = {}
        self.everybody = (float(total), clock())
        self.lock = threading.Lock()

    def _key(self, address):
        ip = ipaddress.ip_address(address.split("%")[0])
        if ip.version == 6 and ip.ipv4_mapped is None:
            ip = ipaddress.ip_network((ip, 64), strict=False).network_address  # one user holds a whole /64
        return hmac.new(self.salt, ip.packed, hashlib.sha256).digest()

    def _level(self, bucket, limit, now):
        tokens, stamp = bucket
        return min(float(limit), tokens + (now - stamp) * limit / 3600.0)

    def allow(self, address):
        key, now = self._key(address), self.clock()
        with self.lock:
            if key not in self.clients and len(self.clients) >= self.max_clients:
                self.clients = {k: v for k, v in self.clients.items()
                                if self._level(v, self.per_client, now) < self.per_client}
                if len(self.clients) >= self.max_clients:
                    return False
            mine = self._level(self.clients.get(key, (self.per_client, now)), self.per_client, now)
            everybody = self._level(self.everybody, self.total, now)
            if mine < 1 or everybody < 1:
                return False
            self.clients[key] = (mine - 1, now)
            self.everybody = (everybody - 1, now)
            return True


class RecordStore:
    """One JSON-lines file per day received; whole files expire."""

    def __init__(self, directory, retention_days, max_bytes, today=lambda: datetime.datetime.now(datetime.timezone.utc).date()):
        self.dir, self.retention_days, self.max_bytes, self.today = pathlib.Path(directory), retention_days, max_bytes, today
        self.dir.mkdir(parents=True, exist_ok=True)
        self.lock = threading.Lock()
        self.purge()

    def purge(self):
        oldest = "records-%s.jsonl" % (self.today() - datetime.timedelta(days=self.retention_days - 1)).strftime("%Y%m%d")
        with self.lock:
            for path in self.dir.glob("records-????????.jsonl"):
                if path.name < oldest:
                    path.unlink()

    def append(self, records):
        """False when the size cap would be exceeded (the client then keeps its queue)."""
        data = b"".join(json.dumps(r, separators=(",", ":"), sort_keys=True).encode() + b"\n" for r in records)
        with self.lock:
            used = sum(p.stat().st_size for p in self.dir.glob("records-????????.jsonl"))
            if used + len(data) > self.max_bytes:
                return False
            with open(self.dir / ("records-%s.jsonl" % self.today().strftime("%Y%m%d")), "ab") as f:
                f.write(data)
                f.flush()
                os.fsync(f.fileno())
        return True


def read_profile(path):
    """The envelope bytes exactly as on disk, or None when nothing publishable is there."""
    if not path:
        return None
    try:
        with open(path, "rb") as f:
            body = f.read(MAX_ENVELOPE_BYTES + 1)
        env = json.loads(body)
        if len(body) > MAX_ENVELOPE_BYTES or not (env["payload"] and env["signature"]):
            return None
    except (OSError, ValueError, KeyError, TypeError, RecursionError):
        return None
    return body


def etag_of(body):
    return '"%s"' % hashlib.sha256(body).hexdigest()[:16]
