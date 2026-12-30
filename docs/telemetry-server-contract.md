# Performance telemetry: server contract

What a production server must do to work with the Motiva client, taken from the source
(`scripts/src/ProfileSync.cpp`, `PerfProfile.cpp`, `ProfileStore.cpp`, `PerfProbe.cpp`).
**Production: `https://perf.roveuth.com` (Cloudflare Worker, since 2026-12-30); profile version 1 published.** "Required" means the client depends on it;
"Recommended" is advice the client does not enforce.

## 1. Transport

- HTTPS with a certificate Windows trusts. Base URL may contain a path; the client appends `/v1/records` and `/v1/profile`.
- No redirects (they are not followed and count as failure). No authentication, no API key, no client ID.
- Cookies are neither stored nor sent. A server `ETag` or `Set-Cookie` is ignored.
- Client headers: `User-Agent: Mozilla/5.0`, `Accept-Language` (system locale), `Accept-Encoding: gzip, deflate`,
  `Connection`, `Host`; plus `Content-Type` (POST) or `If-None-Match` (GET). Observed with Qt 6.12.1.
- Transfer timeout: 15 s. A response over 65536 bytes is aborted. Recommended: send short, uncompressed responses.
- Without authentication anyone can post fake records. Validate every field and treat aggregates as untrusted.

## 2. Client schedule

- First sync 60 s after app start, then a 6 h timer. Only when the user opted in.
- Upload: at most one batch per pass, not before 6 h (minus 5 min) after the last **successful** upload.
  A failed upload is retried at the next pass or app start.
- Profile poll: not before 24 h (minus 5 min) after the last attempt, successful or not.
- `429` and `Retry-After` have no special handling; `429` is just a failure.
- Recommended rate limit: generous per IP (many users share one address), e.g. 60 requests/hour.

## 3. `POST <base>/v1/records`

`Content-Type: application/json`. Body: `{"records":[ {...}, ... ]}` with 1 to 100 records, oldest first.

| Field | Type and values |
|---|---|
| `hour` | integer, Unix seconds rounded down to the hour |
| `kind` | `image`, `video`, `gif`, `other` |
| `fmt` | `jpg jpeg png webp bmp gif avif mp4 webm mov mkv m4v other` |
| `size` | `unknown` or `<=NKB`, N = 64 doubled as needed (`<=64KB`, `<=128KB`, ...) |
| `res` | `unknown`, `<=720p`, `<=1080p`, `<=1440p`, `<=4k`, `>4k` |
| `stage` | `download`, `apply`, `loaded`, `applied`, `failed`, `cancelled` |
| `origin` | only when `stage` is `loaded`: `startup_preview`, `user_selection`, `wallpaper_apply`, `playlist` |
| `codec` | video records only: `mpeg1 mpeg2 mpeg4 h264 h265 vp8 vp9 av1 theora wmv mjpeg unknown` |
| `fps` | with `codec`: `<=24`, `<=30`, `<=60`, `>60`, `unknown` |
| `ms` | integer 0 to 600000 |
| `ok` | boolean |
| `err` | empty, or `[a-z_]{1,24}`. Today: `download_failed`, `apply_failed`, `load_failed`, `player_error`, `superseded`, `superseded_by_load`, `removed`, `shutdown`, `battery_hidden`, `attach_timeout` |
| `pv` | integer, active profile version, 0 = none |
| `gpu` | `nvidia`, `amd`, `intel`, `other`, `unknown` |
| `ram` | integer, installed RAM in GB, rounded; 0 = unknown |
| `os` | Windows product version string, e.g. `11` |
| `app` | app version string (expected from `app.rc`, currently `1.2.0.0`) |

Responses:

- Any `2xx` (e.g. `204`): accepted; the client deletes those records. The response body is ignored.
- Anything else, timeout or redirect: records stay queued (local queue holds at most 500).
- Required: tolerate duplicates. If the reply is lost the same records are sent again, and records have no ID.
- Recommended: `400` for bad JSON or unknown values, `413` over 128 KB. The client retries the same batch after
  any non-2xx, so a server that rejects one record blocks that queue; prefer dropping bad records and returning `204`.

## 4. `GET <base>/v1/profile`

Request header `If-None-Match` is sent only after a profile was activated. Its value is built by the client:
`"` + first 16 lowercase hex characters of SHA-256 of the exact response body it installed + `"`.

| Status | Client behaviour |
|---|---|
| `200` + envelope | verify and install (section 5) |
| `304` | keep current profile |
| `404` or anything else | "fetch failed", nothing changes. Use `404` when no profile is published |

Required: compare `If-None-Match` with the hash of the bytes you serve, computed as above, and serve the
same bytes every time for one profile. A rejected or deferred profile stores no hash and is fetched again.

## 5. Signed profile envelope

```json
{"payload":"<base64 of payload JSON bytes>","signature":"<base64 of 64 bytes>"}
```

- Signature: ECDSA on P-256 over SHA-256 of **the exact decoded payload bytes** (not the base64 text, no re-serialising).
- Signature encoding: `r || s`, each 32 bytes big-endian (64 bytes). DER is rejected.
- Public key encoding: `x || y`, 32 bytes each, written as 128 hex characters (no `04` prefix).
- Standard base64. Whole envelope at most 65536 bytes.

Payload:

```json
{"schema":1,"version":1,"issuedAt":1800000000,"expiresAt":1802592000,
 "rules":[{"match":{"gpuVendor":"any","minRamGb":0},"params":{"verifyWaitMs":600}}]}
```

| Parameter | Default | Allowed (inclusive, whole numbers) |
|---|---|---|
| `verifyWaitMs` | 700 | 300 to 1500 |
| `attachRetryMs` | 300 | 150 to 1000 |
| `downloadTimeoutMs` | 60000 | 15000 to 120000 |

`gpuVendor` is `any`/empty or one of the `gpu` values above; `minRamGb` is a minimum. Matching rules apply in
order and later ones win. Parameters not set use the default.

The whole profile is rejected, and active values stay, on: size over limit; not JSON; missing payload or signature;
bad signature; `schema` not 1; `version` not a positive integer; `issuedAt` <= 0 or `expiresAt` <= `issuedAt`;
lifetime over 90 days; `issuedAt` more than 300 s in the future; `expiresAt` reached; more than 32 rules;
unknown parameter name; non-numeric, fractional or out-of-range value (also in rules that do not match).

Publishing rules:

- `version` must be higher than the highest the client ever activated. To undo a change, publish a higher version.
- A new profile is a "trial" until a wallpaper is verified. A crash or forced exit during the trial rolls it back
  and bans that version on that PC. While a trial is open, newer profiles are deferred.
- An expired stored profile is dropped at the next start (falls back to the previous one or the defaults),
  so re-publish before expiry.
- Opting out stops downloads but does **not** remove an already installed profile.

## 6. Owner setup: keys and configuration

Do this outside the repository (never commit, copy into the project, or upload the private key):

```bash
cd /path/outside/the/repo
openssl ecparam -name prime256v1 -genkey -noout -out motiva_perf_private.pem
openssl ec -in motiva_perf_private.pem -pubout -outform DER | tail -c 64 | xxd -p -c 128
```

The second command prints the 128-hex public key. Restrict access to the private key and back it up securely.
Sign profiles offline where possible; the web server only needs the signed files.

`sign_profile.py KEY PAYLOAD.json OUT.json` (needs the Python `cryptography` package; keep it outside the repo too):

```python
import base64, json, sys
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature
key_path, payload_path, out_path = sys.argv[1:4]
key = serialization.load_pem_private_key(open(key_path, "rb").read(), None)
raw = open(payload_path, "rb").read()
r, s = decode_dss_signature(key.sign(raw, ec.ECDSA(hashes.SHA256())))
env = {"payload": base64.b64encode(raw).decode(),
       "signature": base64.b64encode(r.to_bytes(32, "big") + s.to_bytes(32, "big")).decode()}
open(out_path, "w").write(json.dumps(env))
```

Then set both values in `scripts/include/PerfProfile.h` and rebuild:

- `kProductionPublicKeyHex` = the 128 hex characters.
- `kProductionEndpoint` = `https://your.host` (lowercase `https://`, no trailing `/v1`).

Setting only one, a bad key or the placeholder key fails the build (`static_assert`). Once set, the
`MOTIVA_PERF_ENDPOINT` developer override is ignored and only that URL is used. Expect test changes:
`PerfIntelligenceTests.cpp` asserts the key is not configured, and its loopback sync tests rely on that.
`scripts/tools/mock-perf/` is for development only and its key must never be used in production.

## 7. Live end-to-end checklist

- [ ] Privacy terms published; `telemetry-privacy-draft.md` reviewed and placeholders filled.
- [ ] Server logging matches the terms (IP addresses especially).
- [ ] Key pair made outside the repo; private key not in `git status` or the build output.
- [ ] Both constants set; full build succeeds.
- [ ] Back up `HKCU\Software\Motiva`, the Run key and `%LOCALAPPDATA%\Motiva\Motiva`; close any running Motiva.
- [ ] Remove old dev state in `...\perf-intel\` (its stored highest version would block low versions).
- [ ] Opt-in off: run over 60 s; server receives no request.
- [ ] Opt-in on (Settings > General): apply an image and a video; restart; after 60 s the server gets one POST and one GET.
      (Records made while no server existed are also uploaded. Delete `sync.json` to skip the rate limit.)
- [ ] Records contain only the fields in section 3; no URL, path or file name.
- [ ] Publish a valid version 1: log shows activation; next verified apply confirms the trial (`state.json` `trial:false`).
- [ ] Next poll sends `If-None-Match` and gets `304`.
- [ ] Tampered, expired, out-of-range and wrong-key profiles are all rejected.
- [ ] Server down or returning 500: wallpapers unaffected, records stay queued.
- [ ] Opt-out: no further requests, `perf-records.jsonl` removed.
- [ ] Restore the backup.
