"""Profile signing and serving, TLS, options and validator tests (loopback only)."""
import base64, contextlib, datetime, io, ipaddress, json, socket, ssl, time, unittest

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.utils import encode_dss_signature
from cryptography.x509.oid import NameOID

import server, sign_profile, validation
from test_perf_server import GOOD, VIDEO, Served, payload, write_key


class Profile(Served):
    def setUp(self):
        super().setUp()
        self.key = ec.generate_private_key(ec.SECP256R1())
        write_key(self.tmp / "throwaway.pem", self.key)

    def test_missing_or_junk_profile_is_404(self):
        self.start()
        self.assertEqual(404, self.request("GET", "/v1/profile")[0])
        for junk in (b"junk", b"[]", b'{"payload":"","signature":""}', b" " * 70000):
            self.profile.write_bytes(junk)
            self.assertEqual(404, self.request("GET", "/v1/profile")[0])

    def test_signed_profile_is_served_exactly_and_revalidates(self):
        self.start()
        (self.tmp / "p.json").write_text(json.dumps(payload()))
        with contextlib.redirect_stdout(io.StringIO()):
            sign_profile.main([str(self.tmp / "throwaway.pem"), str(self.tmp / "p.json"), str(self.profile)])
        status, headers, body = self.request("GET", "/v1/profile")
        self.assertEqual((200, self.profile.read_bytes()), (status, body))
        self.assertNotIn("Set-Cookie", headers)
        tag = server.etag_of(body)
        self.assertEqual(304, self.request("GET", "/v1/profile", headers={"If-None-Match": tag})[0])
        self.assertEqual(200, self.request("GET", "/v1/profile", headers={"If-None-Match": '"0"'})[0])

    def test_signature_is_raw_r_s_over_exact_bytes(self):
        raw = json.dumps(payload(), indent=3).encode()
        env = json.loads(sign_profile.sign(self.key, raw))
        sig = base64.b64decode(env["signature"])
        self.assertEqual((raw, 64), (base64.b64decode(env["payload"]), len(sig)))
        der = encode_dss_signature(int.from_bytes(sig[:32], "big"), int.from_bytes(sig[32:], "big"))
        self.key.public_key().verify(der, raw, ec.ECDSA(hashes.SHA256()))  # raises when wrong
        self.assertEqual(128, len(sign_profile.public_key_hex(self.key)))

    def test_refuses_profiles_the_client_would_reject(self):
        now = int(time.time())
        rule = lambda **params: [{"params": params}]
        for bad in (payload(schema=2), payload(version=0), payload(version=1.5), payload(expiresAt=now - 1),
                    payload(issuedAt=now + 900), payload(expiresAt=now + 91 * 86400), payload(rules=[{}] * 33),
                    payload(rules=rule(verifyWaitMs=5)), payload(rules=rule(killProcess=1)),
                    payload(rules=rule(verifyWaitMs=True)), payload(extra=1),
                    payload(rules=[{"match": {"gpuVendor": "acme"}}])):
            with self.assertRaises(SystemExit, msg=bad):
                sign_profile.sign(self.key, json.dumps(bad).encode())

    def test_refuses_key_inside_the_repo_and_wrong_curve(self):
        inside = sign_profile.forbidden_root() / "never-created.pem"
        with self.assertRaisesRegex(SystemExit, "outside"):
            sign_profile.load_key(inside)
        write_key(self.tmp / "other.pem", ec.generate_private_key(ec.SECP384R1()))
        with self.assertRaisesRegex(SystemExit, "P-256"):
            sign_profile.load_key(self.tmp / "other.pem")


class Tls(Served):
    def test_https_round_trip_and_plain_client_does_not_block(self):
        key = ec.generate_private_key(ec.SECP256R1())
        name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, "localhost")])
        now = datetime.datetime.now(datetime.timezone.utc)
        cert = (x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(key.public_key())
                .serial_number(1).not_valid_before(now - datetime.timedelta(minutes=1))
                .not_valid_after(now + datetime.timedelta(hours=1))
                .add_extension(x509.SubjectAlternativeName([x509.IPAddress(ipaddress.ip_address("127.0.0.1"))]), False)
                .sign(key, hashes.SHA256()))
        (self.tmp / "c.pem").write_bytes(cert.public_bytes(serialization.Encoding.PEM))
        write_key(self.tmp / "k.pem", key)
        tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.load_cert_chain(self.tmp / "c.pem", self.tmp / "k.pem")
        self.start(tls=tls)
        with socket.create_connection(self.srv.server_address):  # idle client, no handshake
            context = ssl.create_default_context(cafile=str(self.tmp / "c.pem"))
            self.assertEqual(404, self.request("GET", "/v1/profile", context=context)[0])


class Options(unittest.TestCase):
    def test_plain_http_stays_on_loopback(self):
        with contextlib.redirect_stderr(io.StringIO()):
            for argv in (["--host", "0.0.0.0"], ["--cert", "c"], ["--retention-days", "0"]):
                with self.assertRaises(SystemExit):
                    server.parse_args(["--data-dir", "d", *argv])
        server.parse_args(["--data-dir", "d", "--host", "0.0.0.0", "--allow-plain-http"])


class Validator(unittest.TestCase):
    def test_every_allowed_value(self):
        for field, allowed in validation._ENUMS.items():
            for value in allowed:
                rec = dict(GOOD, **{field: value})
                if value == "loaded" and field == "stage":
                    rec["origin"] = "playlist"
                self.assertTrue(validation.valid_record(rec), rec)
        for os_name in ("10", "11", "8.1", "Server 2022", "2012 R2", "unknown"):
            self.assertTrue(validation.valid_record(dict(GOOD, os=os_name)), os_name)
        without_codec = dict(GOOD, kind="video", stage="cancelled", ok=False, err="superseded_by_load")
        self.assertTrue(validation.valid_record(without_codec))

    def test_rejections(self):
        changes = [{"hour": 3601}, {"hour": "3600"}, {"ms": -1}, {"ms": 600001}, {"ms": 1.5}, {"ok": 1},
                   {"err": "C:\\a"}, {"err": "a" * 25}, {"pv": True}, {"ram": -1}, {"os": "my-pc"},
                   {"app": "x"}, {"size": "<=100KB"}, {"kind": []}, {"stage": "meta"}, {"origin": "playlist"},
                   {"codec": "h264", "fps": "<=30"}]
        for change in changes:
            self.assertFalse(validation.valid_record(dict(GOOD, **change)), change)
        for bad in (dict(VIDEO, codec="x"), {k: v for k, v in VIDEO.items() if k != "fps"},
                    {k: v for k, v in VIDEO.items() if k != "origin"}, {k: v for k, v in GOOD.items() if k != "gpu"},
                    None, [], "x"):
            self.assertFalse(validation.valid_record(bad), bad)

if __name__ == "__main__":
    unittest.main()
