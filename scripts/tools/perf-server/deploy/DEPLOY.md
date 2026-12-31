# Deploy the reference server (Linux VPS, nginx, Let's Encrypt)

For a Debian or Ubuntu style server with systemd and Python 3.9+. **Not yet tested on a Linux server.**
Replace `perf.example.com` with your host name and `user` with your login. Point the DNS record at the
server and open ports 80 and 443 first. **The profile signing private key never goes on the server or
into the repository.**

1. On your machine, from `scripts/tools/perf-server`, copy the three server files and two configs:

   ```bash
   scp server.py storage.py validation.py deploy/motiva-perf.service deploy/motiva-perf.nginx.conf user@perf.example.com:/tmp/
   ```

2. On the server, install packages, create the unprivileged user and put the files in place
   (`sed` removes Windows line endings):

   ```bash
   sudo apt update && sudo apt install -y python3 nginx certbot python3-certbot-nginx curl
   sudo useradd --system --no-create-home --shell /usr/sbin/nologin motiva-perf
   cd /tmp
   sed -i 's/\r$//' server.py storage.py validation.py motiva-perf.service motiva-perf.nginx.conf
   sed -i 's/perf\.example\.com/YOUR.HOST.NAME/g' motiva-perf.nginx.conf
   sudo install -d -m 755 /opt/motiva-perf
   sudo install -m 644 server.py storage.py validation.py /opt/motiva-perf/
   ```

3. Install and start the unit:

   ```bash
   sudo install -m 644 motiva-perf.service /etc/systemd/system/
   sudo systemctl daemon-reload
   sudo systemctl enable --now motiva-perf
   systemctl status motiva-perf --no-pager
   ```

4. Get the certificate, then enable the site:

   ```bash
   sudo certbot certonly --nginx -d perf.example.com --deploy-hook "systemctl reload nginx"
   sudo install -m 644 motiva-perf.nginx.conf /etc/nginx/sites-available/motiva-perf
   sudo ln -s /etc/nginx/sites-available/motiva-perf /etc/nginx/sites-enabled/
   sudo nginx -t && sudo systemctl reload nginx
   sudo certbot renew --dry-run
   ```

5. On your own machine (PowerShell; needs `pip install cryptography`), sign a profile. Work in a folder
   outside the repository; the values below equal the client defaults:

   ```powershell
   $repo = "D:\path\to\Motiva"; $key = "D:\secure\motiva_perf_private.pem"
   python -c "import json,time; n=int(time.time()); open('payload.json','w').write(json.dumps({'schema':1,'version':1,'issuedAt':n,'expiresAt':n+30*86400,'rules':[{'match':{'gpuVendor':'any','minRamGb':0},'params':{'verifyWaitMs':700}}]}))"
   python "$repo\scripts\tools\perf-server\sign_profile.py" $key payload.json profile.json
   scp profile.json user@perf.example.com:/tmp/
   ```

   Use a higher `version` than any published before, and publish again before it expires (here 30 days).

6. On the server, publish it (no restart needed):

   ```bash
   sudo install -o motiva-perf -g motiva-perf -m 640 /tmp/profile.json /var/lib/motiva-perf/profile.tmp
   sudo mv /var/lib/motiva-perf/profile.tmp /var/lib/motiva-perf/profile.json
   ```

7. Check from any machine with a POSIX shell. The first command must show `200` and the JSON envelope,
   the second `204`:

   ```bash
   curl -sS -w '\n%{http_code}\n' https://perf.example.com/v1/profile
   curl -sS -o /dev/null -w '%{http_code}\n' -H 'Content-Type: application/json' \
     --data '{"records":[{"hour":1798588800,"kind":"image","fmt":"png","size":"<=512KB","res":"<=1080p","stage":"apply","ms":120,"ok":true,"err":"","pv":0,"gpu":"unknown","ram":0,"os":"11","app":"0.0.0"}]}' \
     https://perf.example.com/v1/records
   ```

   `204` alone does not prove the record was kept (invalid records are dropped with the same status), so
   on the server confirm it was stored. `"app":"0.0.0"` marks it as a test record.

   ```bash
   sudo sh -c 'grep -h "\"app\":\"0.0.0\"" /var/lib/motiva-perf/data/records-*.jsonl'
   ```

Then set `kProductionEndpoint` and `kProductionPublicKeyHex` together and run the live checklist
(`docs/telemetry-server-contract.md`, sections 6 and 7).
