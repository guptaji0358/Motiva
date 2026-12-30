# Telemetry server as a Cloudflare Worker (https://perf.roveuth.com)

Same contract as `../perf-server` (`docs/telemetry-server-contract.md`). **Deployed 2026-12-30
(steps 1-4 done, profile version 1 published, expires about 2027-01-29).** The signing private key never goes to Cloudflare or
into the repository. Needs Node 22.13+, Wrangler 4.36+, and the `roveuth.com` zone in your Cloudflare account.

Run in PowerShell from `scripts/tools/perf-worker`:

1. Sign in (opens a browser): `npx wrangler login`
2. Create the database, then paste the printed id over `REPLACE_WITH_ID_FROM_D1_CREATE` in
   `wrangler.jsonc`: `npx wrangler d1 create motiva-perf`
3. Create the tables: `npx wrangler d1 execute motiva-perf --remote --file schema.sql`
4. Deploy (also creates the `perf` DNS record and certificate): `npx wrangler deploy`
5. Sign and publish a profile (needs `pip install cryptography`; use a higher `version` every time):

   ```powershell
   $key = "D:\secure\motiva_perf_private.pem"
   python -c "import json,time; n=int(time.time()); open('payload.json','w').write(json.dumps({'schema':1,'version':1,'issuedAt':n,'expiresAt':n+30*86400,'rules':[{'match':{'gpuVendor':'any','minRamGb':0},'params':{'verifyWaitMs':700}}]}))"
   python ../perf-server/sign_profile.py $key payload.json profile.json
   node publish-profile.mjs profile.json | Set-Content -Encoding ascii profile.sql
   npx wrangler d1 execute motiva-perf --remote --file profile.sql
   ```

6. Check: the first must print the envelope and `200`, the second `204`, the third one stored row.

   ```powershell
   curl.exe -sS -A "Mozilla/5.0" -w "`n%{http_code}`n" https://perf.roveuth.com/v1/profile
   '{"records":[{"hour":1798588800,"kind":"image","fmt":"png","size":"<=512KB","res":"<=1080p","stage":"apply","ms":120,"ok":true,"err":"","pv":0,"gpu":"unknown","ram":0,"os":"11","app":"0.0.0"}]}' | curl.exe -sS -A "Mozilla/5.0" -o NUL -w "%{http_code}`n" -H "Content-Type: application/json" --data-binary "@-" https://perf.roveuth.com/v1/records
   npx wrangler d1 execute motiva-perf --remote --command "SELECT day, body FROM records"
   ```

   A `403` or an HTML challenge page means a Cloudflare security rule is blocking the app too: add a
   WAF skip rule (and turn Bot Fight Mode off) for `perf.roveuth.com`.

Then set `kProductionEndpoint` = `https://perf.roveuth.com` and `kProductionPublicKeyHex` together.

## Differences from the Python server, and what to put in the privacy terms

- Cloudflare receives every request, so it sees client IP addresses: name it as a processor.
- The code stores and logs no address (Workers observability is off). Also check zone-level logging.
- Records are deleted after 90 days by a daily cron, but D1 Time Travel can still restore deleted rows
  for 7 days (Free plan) or 30 days (Paid).
- Rate limits are 10 requests a minute per address (IPv6: /64) and 2000 a minute in total, counted per
  Cloudflare location, so they are approximate.
- There is no store-size setting; a full database answers `503` and clients keep their records.
- Free plan limits (500 MB per database, daily request and write quotas) apply.
