// node --test   (Node 22.13+; the parity test also needs python)
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import { readFileSync } from "node:fs";
import { DatabaseSync } from "node:sqlite";
import { test } from "node:test";
import { fileURLToPath } from "node:url";

import { validRecord } from "../src/validation.js";
import worker, { rateKey, today } from "../src/worker.js";

const file = (p) => fileURLToPath(new URL(p, import.meta.url));
const GOOD = {
  hour: 1798588800, kind: "image", fmt: "png", size: "<=512KB", res: "<=1080p", stage: "apply",
  ms: 120, ok: true, err: "", pv: 0, gpu: "unknown", ram: 0, os: "11", app: "1.2.0.0",
};

// The D1 methods the Worker uses, on a real SQLite database with the real schema.
function fakeEnv({ allow = true } = {}) {
  const db = new DatabaseSync(":memory:");
  db.exec(readFileSync(file("../schema.sql"), "utf8"));
  const limiter = { limit: async () => ({ success: allow }) };
  const statement = (sql, args = []) => ({
    bind: (...next) => statement(sql, next),
    run: async () => db.prepare(sql).run(...args),
    first: async () => db.prepare(sql).get(...args) ?? null,
  });
  return { db, env: { DB: { prepare: statement }, PER_CLIENT: limiter, EVERYBODY: limiter, RETENTION_DAYS: "90" } };
}

const call = (env, path, init = {}) => worker.fetch(new Request("https://perf.test" + path, init), env);
const post = (env, body, type = "application/json") =>
  call(env, "/v1/records", { method: "POST", headers: { "Content-Type": type }, body });
const count = (db) => db.prepare("SELECT count(*) AS n FROM records").get().n;

test("stores good records and drops bad ones with 204", async () => {
  const { db, env } = fakeEnv();
  const res = await post(env, JSON.stringify({ records: [GOOD, { ...GOOD, path: "C:/x" }] }));
  assert.equal(res.status, 204);
  assert.equal(count(db), 1);
  assert.deepEqual(JSON.parse(db.prepare("SELECT body FROM records").get().body), GOOD);
});

test("refuses bad requests without storing", async () => {
  const { db, env } = fakeEnv();
  assert.equal((await post(env, "{}", "text/plain")).status, 415);
  for (const body of ["x", "null", "{}", '{"records":[]}', '{"records":[1],"a":1}']) {
    assert.equal((await post(env, body)).status, 400, body);
  }
  assert.equal((await post(env, JSON.stringify({ records: Array(101).fill(GOOD) }))).status, 400);
  assert.equal((await post(env, "x".repeat(128 * 1024 + 1))).status, 413);
  assert.equal((await call(env, "/v1/records")).status, 404);
  assert.equal((await call(env, "/")).status, 404);
  assert.equal(count(db), 0);
});

test("rate limit answers 429 before touching the database", async () => {
  const { db, env } = fakeEnv({ allow: false });
  assert.equal((await post(env, JSON.stringify({ records: [GOOD] }))).status, 429);
  assert.equal(count(db), 0);
});

test("a full database answers 503 so the client keeps its records", async () => {
  const { db, env } = fakeEnv();
  db.exec("DROP TABLE records");
  assert.equal((await post(env, JSON.stringify({ records: [GOOD] }))).status, 503);
});

test("serves the published profile byte for byte, with the client's ETag rule", async () => {
  const { db, env } = fakeEnv();
  assert.equal((await call(env, "/v1/profile")).status, 404);
  const sql = execFileSync(process.execPath, [file("../publish-profile.mjs"), file("envelope.json")], { encoding: "utf8" });
  db.exec(sql);
  const served = Buffer.from(await (await call(env, "/v1/profile")).arrayBuffer());
  const original = readFileSync(file("envelope.json"));
  assert.deepEqual(served, original);
  const etag = `"${createHash("sha256").update(original).digest("hex").slice(0, 16)}"`;
  assert.equal((await call(env, "/v1/profile", { headers: { "If-None-Match": etag } })).status, 304);
});

test("cron removes only records older than the retention", async () => {
  const { db, env } = fakeEnv();
  const insert = db.prepare("INSERT INTO records (day, body) VALUES (?, '{}')");
  [0, 89, 90, 200].forEach((back) => insert.run(today(back)));
  await worker.scheduled({}, env);
  assert.equal(count(db), 2);
});

test("IPv6 addresses are limited per /64", () => {
  assert.equal(rateKey("2001:db8:1:2:3:4:5:6"), rateKey("2001:0db8:0001:0002::1"));
  assert.notEqual(rateKey("2001:db8:1:2::1"), rateKey("2001:db8:1:3::1"));
  assert.equal(rateKey("203.0.113.9"), "203.0.113.9");
});

test("record rules match the Python server's", () => {
  const odd = [null, true, false, 0, 1, -1, 3600, 3601, 600001, 2 ** 31, 1.5, "", "x", "11", "8.1", "Server 2022",
    "2012 R2", "1.2.0.0", "1.2.3.4.5", "<=64KB", "<=100KB", "video", "loaded", "mp4", "h264", "<=30",
    "playlist", "load_failed", "Bad-Err", "11\n", [], {}];
  const video = { ...GOOD, kind: "video", stage: "loaded", origin: "playlist", codec: "h264", fps: "<=30" };
  const cases = [GOOD, video, [], "x", null];
  for (const base of [GOOD, video]) {
    for (const key of [...Object.keys(video), "extra", "__proto__x"]) {
      const without = { ...base };
      delete without[key];
      cases.push(without, ...odd.map((v) => ({ ...base, [key]: v })));
    }
  }
  const python = "import json,sys; from validation import valid_record as v; print(json.dumps([v(r) for r in json.load(sys.stdin)]))";
  const expected = JSON.parse(execFileSync("python", ["-c", python], {
    cwd: file("../../perf-server"), input: JSON.stringify(cases), encoding: "utf8",
    env: { ...process.env, PYTHONDONTWRITEBYTECODE: "1" },
  }));
  cases.forEach((c, i) => assert.equal(validRecord(c), expected[i], JSON.stringify(c)));
  assert.ok(expected.includes(true) && expected.includes(false));
});
