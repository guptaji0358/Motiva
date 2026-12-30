// Allowlist for uploaded records: a port of ../../perf-server/validation.py (valid_record).
// Change both together with the client. test/worker.test.mjs compares the two.

export const MAX_BATCH = 100;

const words = (s) => s.split(" ");
const SIZES = ["unknown", ...Array.from({ length: 25 }, (_, i) => `<=${64 * 2 ** i}KB`)];
const ENUMS = {
  kind: words("image video gif other"),
  fmt: words("jpg jpeg png webp bmp gif avif mp4 webm mov mkv m4v other"),
  size: SIZES,
  res: ["unknown", "<=720p", "<=1080p", "<=1440p", "<=4k", ">4k"],
  stage: words("download apply loaded applied failed cancelled"),
  gpu: words("nvidia amd intel other unknown"),
};
const ORIGINS = words("startup_preview user_selection wallpaper_apply playlist");
const CODECS = words("mpeg1 mpeg2 mpeg4 h264 h265 vp8 vp9 av1 theora wmv mjpeg unknown");
const FPS = ["<=24", "<=30", "<=60", ">60", "unknown"];
const REQUIRED = words("hour kind fmt size res stage ms ok err pv gpu ram os app");
const OPTIONAL = ["origin", "codec", "fps"];
const ERR = /^[a-z_]{1,24}$/;
const OS = /^(?:unknown|(Server )?\d{1,4}(\.\d{1,2})?( ?Server)?( ?R2)?)$/;
const APP = /^\d{1,5}(\.\d{1,5}){0,3}$/;

const int = (v, low, high) => Number.isInteger(v) && v >= low && v <= high;
const oneOf = (v, allowed) => typeof v === "string" && allowed.includes(v);
const match = (v, pattern) => typeof v === "string" && pattern.test(v);

export function validRecord(rec) {
  if (rec === null || typeof rec !== "object" || Array.isArray(rec)) return false;
  const has = (k) => Object.hasOwn(rec, k);
  if (!REQUIRED.every(has)) return false;
  if (!Object.keys(rec).every((k) => REQUIRED.includes(k) || OPTIONAL.includes(k))) return false;
  if (!Object.entries(ENUMS).every(([k, allowed]) => oneOf(rec[k], allowed))) return false;
  if (!int(rec.hour, 0, 4102444800) || rec.hour % 3600 !== 0) return false;
  if (!int(rec.ms, 0, 600000) || !int(rec.pv, 0, 2 ** 31 - 1) || !int(rec.ram, 0, 65536)) return false;
  if (typeof rec.ok !== "boolean" || !(rec.err === "" || match(rec.err, ERR))) return false;
  if (!match(rec.os, OS) || !match(rec.app, APP)) return false;
  if (has("origin") !== (rec.stage === "loaded")) return false;
  if (has("origin") && !oneOf(rec.origin, ORIGINS)) return false;
  if (has("codec") !== has("fps")) return false;
  if (has("codec")) return rec.kind === "video" && oneOf(rec.codec, CODECS) && oneOf(rec.fps, FPS);
  return true;
}
