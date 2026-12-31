"""Allowlists for uploaded records and profile payloads (stdlib only).

Mirrors docs/telemetry-server-contract.md sections 3 and 5 and the client's
PerfProbe.cpp / PerfProfile.cpp. Change these together with the client."""
import re

MAX_BATCH = 100
MAX_ENVELOPE_BYTES = 64 * 1024
MAX_LIFETIME_SECS = 90 * 86400

_FORMATS = "jpg jpeg png webp bmp gif avif mp4 webm mov mkv m4v other".split()
_SIZES = ["unknown"] + ["<=%dKB" % (64 << i) for i in range(25)]  # 64 KB .. 1 TB
_ENUMS = {
    "kind": "image video gif other".split(),
    "fmt": _FORMATS,
    "size": _SIZES,
    "res": ["unknown", "<=720p", "<=1080p", "<=1440p", "<=4k", ">4k"],
    "stage": "download apply loaded applied failed cancelled".split(),
    "gpu": "nvidia amd intel other unknown".split(),
}
_ORIGINS = "startup_preview user_selection wallpaper_apply playlist".split()
_CODECS = "mpeg1 mpeg2 mpeg4 h264 h265 vp8 vp9 av1 theora wmv mjpeg unknown".split()
_FPS = ["<=24", "<=30", "<=60", ">60", "unknown"]
_REQUIRED = set("hour kind fmt size res stage ms ok err pv gpu ram os app".split())
_OPTIONAL = {"origin", "codec", "fps"}
_ERR = re.compile(r"[a-z_]{1,24}")
# QSysInfo::productVersion() on Windows: "11", "10", "8.1", "2012 R2", "Server 2022".
_OS = re.compile(r"unknown|(Server )?\d{1,4}(\.\d{1,2})?( ?Server)?( ?R2)?")
_APP = re.compile(r"\d{1,5}(\.\d{1,5}){0,3}")

PARAMS = {  # name: (min, max)
    "verifyWaitMs": (300, 1500),
    "attachRetryMs": (150, 1000),
    "downloadTimeoutMs": (15000, 120000),
}


def _int(value, low, high):
    return type(value) is int and low <= value <= high  # bool is not an int here


def _one_of(value, allowed):
    return isinstance(value, str) and value in allowed


def _match(value, pattern):
    return isinstance(value, str) and pattern.fullmatch(value) is not None


def valid_record(rec):
    """True when rec has only allowlisted fields, each with an allowed value."""
    if not isinstance(rec, dict):
        return False
    keys = set(rec)
    if not _REQUIRED <= keys or keys - _REQUIRED - _OPTIONAL:
        return False
    if not all(_one_of(rec[k], allowed) for k, allowed in _ENUMS.items()):
        return False
    if not (_int(rec["hour"], 0, 4102444800) and rec["hour"] % 3600 == 0):
        return False
    if not (_int(rec["ms"], 0, 600000) and _int(rec["pv"], 0, 2**31 - 1) and _int(rec["ram"], 0, 65536)):
        return False
    if type(rec["ok"]) is not bool or not (rec["err"] == "" or _match(rec["err"], _ERR)):
        return False
    if not (_match(rec["os"], _OS) and _match(rec["app"], _APP)):
        return False
    if ("origin" in rec) != (rec["stage"] == "loaded"):
        return False
    if "origin" in rec and not _one_of(rec["origin"], _ORIGINS):
        return False
    if ("codec" in rec) != ("fps" in rec):
        return False
    if "codec" in rec:
        return rec["kind"] == "video" and _one_of(rec["codec"], _CODECS) and _one_of(rec["fps"], _FPS)
    return True


def payload_error(payload, now):
    """None when the client would accept this profile payload at time `now`, else why not."""
    top = {"schema", "version", "issuedAt", "expiresAt", "rules"}
    if not isinstance(payload, dict) or set(payload) - top:
        return "payload must be an object with only " + ", ".join(sorted(top))
    if payload.get("schema") != 1 or type(payload.get("schema")) is not int:
        return "schema must be 1"
    if not _int(payload.get("version"), 1, 2**31 - 1):
        return "version must be a positive integer"
    issued, expires = payload.get("issuedAt"), payload.get("expiresAt")
    if not (_int(issued, 1, 2**53) and _int(expires, 1, 2**53) and expires > issued):
        return "invalid validity window"
    if expires - issued > MAX_LIFETIME_SECS:
        return "validity window over 90 days"
    if now + 300 < issued:
        return "issuedAt is in the future"
    if now >= expires:
        return "profile already expired"
    rules = payload.get("rules")
    if not isinstance(rules, list) or len(rules) > 32:
        return "rules must be a list of at most 32"
    for rule in rules:
        if not isinstance(rule, dict) or set(rule) - {"match", "params"}:
            return "each rule may hold only match and params"
        match, params = rule.get("match", {}), rule.get("params", {})
        if not isinstance(match, dict) or set(match) - {"gpuVendor", "minRamGb"}:
            return "match may hold only gpuVendor and minRamGb"
        if match.get("gpuVendor", "any") not in ["any", ""] + _ENUMS["gpu"]:
            return "unknown gpuVendor"
        if not _int(match.get("minRamGb", 0), 0, 65536):
            return "minRamGb must be a whole number"
        if not isinstance(params, dict):
            return "params must be an object"
        for name, value in params.items():
            if name not in PARAMS:
                return "parameter not allowed: " + name
            if not _int(value, *PARAMS[name]):
                return "parameter out of range: " + name
    return None
