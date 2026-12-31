#!/usr/bin/env python3
"""Sign a performance profile offline. Needs the `cryptography` package.

  sign_profile.py KEY.pem PAYLOAD.json OUT.json   validate, sign and write the envelope
  sign_profile.py --public-key KEY.pem            print the 128-hex key for PerfProfile.h

KEY.pem must be outside this repository (or outside this folder when deployed alone)."""
import base64, getpass, json, os, pathlib, sys, time

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature

from validation import MAX_ENVELOPE_BYTES, payload_error


def forbidden_root():
    here = pathlib.Path(__file__).resolve().parent
    return next((p for p in [here, *here.parents] if (p / ".git").exists()), here)


def load_key(path):
    path = pathlib.Path(path).resolve()
    if path.is_relative_to(forbidden_root()):
        raise SystemExit("refusing a private key stored inside %s; move it outside" % forbidden_root())
    data = path.read_bytes()
    try:
        password = None
        if b"ENCRYPTED" in data:
            password = getpass.getpass("key passphrase: ").encode()
        key = serialization.load_pem_private_key(data, password)
    except (ValueError, TypeError):
        raise SystemExit("could not load the private key (wrong passphrase or not a PEM key)")
    if not isinstance(key, ec.EllipticCurvePrivateKey) or key.curve.name != "secp256r1":
        raise SystemExit("the key must be ECDSA P-256 (prime256v1)")
    return key


def public_key_hex(key):
    n = key.public_key().public_numbers()
    return (n.x.to_bytes(32, "big") + n.y.to_bytes(32, "big")).hex()


def sign(key, raw, now=None):
    """Envelope bytes for the exact payload bytes `raw`; SystemExit if the client would reject them."""
    try:
        payload = json.loads(raw.decode("utf-8"))
    except (ValueError, RecursionError):
        raise SystemExit("payload is not JSON (UTF-8 without BOM)")
    error = payload_error(payload, int(time.time()) if now is None else now)
    if error:
        raise SystemExit("not signed: " + error)
    r, s = decode_dss_signature(key.sign(raw, ec.ECDSA(hashes.SHA256())))
    envelope = json.dumps({"payload": base64.b64encode(raw).decode(),
                           "signature": base64.b64encode(r.to_bytes(32, "big") + s.to_bytes(32, "big")).decode()},
                          separators=(",", ":")).encode()
    if len(envelope) > MAX_ENVELOPE_BYTES:
        raise SystemExit("not signed: envelope over 64 KB")
    return envelope


def main(argv):
    if len(argv) == 2 and argv[0] == "--public-key":
        print(public_key_hex(load_key(argv[1])))
        return
    if len(argv) != 3:
        raise SystemExit(__doc__)
    key_path, payload_path, out_path = argv
    out = pathlib.Path(out_path)
    if out.resolve() == pathlib.Path(key_path).resolve():
        raise SystemExit("the output would overwrite the key")
    envelope = sign(load_key(key_path), pathlib.Path(payload_path).read_bytes())
    temp = out.with_name(out.name + ".tmp")
    temp.write_bytes(envelope)
    os.replace(temp, out)  # the server never sees a half-written profile
    print("wrote %s (%d bytes)" % (out, len(envelope)))


if __name__ == "__main__":
    main(sys.argv[1:])
