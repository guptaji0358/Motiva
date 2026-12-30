# Motiva performance telemetry: reference server

Implements `docs/telemetry-server-contract.md`. **Nothing is deployed, and no production key is compiled in.**

| File | Purpose |
|---|---|
| `server.py` | `POST <base>/v1/records`, `GET <base>/v1/profile` |
| `storage.py` | rate limiter, record files with expiry, profile file |
| `validation.py` | allowlists for records and profiles (change together with the client) |
| `sign_profile.py` | offline signing; the only part that needs `cryptography` |
| `test_*.py` | `python -m unittest -v` from this folder (tests need `cryptography`) |
| `deploy/` | systemd unit, nginx site and step-by-step `DEPLOY.md` (not yet tested on Linux) |

A Cloudflare Worker version of the same API is in `../perf-worker/`.

The server needs Python 3.9+ and nothing else. Copy `server.py`, `storage.py` and `validation.py`.
The server never needs the profile signing key; do not put that key on the server.

## Deploy behind a reverse proxy (recommended)

```bash
python3 server.py --data-dir /var/lib/motiva-perf/data --profile /var/lib/motiva-perf/profile.json \
  --client-ip-header X-Forwarded-For --retention-days 90
```

It listens on `127.0.0.1:8787`. Run it as an unprivileged user under a service manager with restart on
failure. nginx example (the certificate must be one Windows trusts, e.g. from Let's Encrypt):

```nginx
server {
    listen 443 ssl;
    server_name perf.example.com;
    ssl_certificate     /etc/letsencrypt/live/perf.example.com/fullchain.pem;
    ssl_certificate_key /etc/letsencrypt/live/perf.example.com/privkey.pem;
    access_log off;
    error_log  /dev/null;          # nginx error lines contain client addresses
    client_max_body_size 128k;
    location /v1/ {
        proxy_pass http://127.0.0.1:8787;
        proxy_set_header X-Forwarded-For $proxy_add_x_forwarded_for;
    }
}
```

`--client-ip-header` is read only on connections from loopback, and the last entry is used. If the proxy
connects from another address (container network), or a CDN sits in front of it, all users share one
rate bucket: raise `--rate-per-hour` or limit at the edge instead.

## Or terminate TLS in Python

```bash
python3 server.py --host 0.0.0.0 --port 8443 --cert fullchain.pem --key privkey.pem --data-dir data --profile profile.json
```

`--cert`/`--key` are the TLS pair, unrelated to the profile key. Restart after renewing the certificate.
Plain HTTP on a non-loopback address is refused unless `--allow-plain-http` is given.
Use `--base-path /motiva` when the client's endpoint URL has a path.

## Publish a profile

Create the key outside the repository (contract section 6). On your own machine, not the server:

```bash
python sign_profile.py --public-key /secure/motiva_perf_private.pem      # value for kProductionPublicKeyHex
python sign_profile.py /secure/motiva_perf_private.pem payload.json profile.json
```

Then copy `profile.json` to the server (copy to a temporary name, then rename). No restart is needed.
Payload format and rules: contract section 5. The tool refuses payloads the client would reject, and
refuses a key stored inside the repository. It cannot know what clients already hold: always use a
higher `version` than the last one published, and re-publish before `expiresAt`. With no profile the
server answers `404`.

## What it stores and logs

- Records: `data/records-YYYYMMDD.jsonl` (day received, UTC), only the validated fields of section 3.
  Files older than `--retention-days` (default 90) are deleted at start and hourly. The retention in the
  published privacy terms must match, including for any backup of this folder.
- No access log. Client addresses and headers are not written anywhere by this program. The rate
  limiter holds a salted hash of the address (IPv6: its /64) in memory until restart.
- The proxy, firewall, CDN and hosting provider can still log addresses. Check them against the terms.

## Behaviour

- Invalid records in a valid batch are dropped and the batch gets `204`, because the client resends
  a refused batch forever. A bad batch shape is `400`, over 128 KB `413`, no length `411`, not JSON type `415`.
- Over 60 requests/hour per address (`--rate-per-hour`) or `--total-rate-per-hour`: `429`.
- Store over `--max-store-mb` (default 512): `503`, and clients keep their records queued.
- There is no authentication, so anyone can send fake records: treat the data as untrusted.
- A client release that adds a field or value needs `validation.py` updated first, or such records are dropped.
