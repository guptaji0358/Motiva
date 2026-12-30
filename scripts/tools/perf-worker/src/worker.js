// Motiva performance telemetry as a Cloudflare Worker (docs/telemetry-server-contract.md).
//   POST /v1/records  store allowlisted records in D1
//   GET  /v1/profile  serve the published, pre-signed profile (no private key here)
// Client addresses and headers are never stored or logged by this code.
import { MAX_BATCH, validRecord } from "./validation.js";

const MAX_BODY = 128 * 1024;
const MAX_ENVELOPE = 64 * 1024;

const reply = (status, body = null, headers = {}) =>
  new Response(body, { status, headers: { "Cache-Control": "no-store, no-transform", ...headers } });

// One user holds a whole IPv6 /64, so limit by prefix.
export function rateKey(address) {
  if (!address.includes(":") || address.includes(".")) return address;
  const [head, tail] = address.split("::");
  const left = head ? head.split(":") : [];
  const right = tail ? tail.split(":") : [];
  const zeros = Array(Math.max(0, 8 - left.length - right.length)).fill("0");
  return [...left, ...zeros, ...right].slice(0, 4).map((g) => parseInt(g, 16).toString(16)).join(":");
}

async function allowed(request, env) {
  const mine = await env.PER_CLIENT.limit({ key: rateKey(request.headers.get("CF-Connecting-IP") || "unknown") });
  if (!mine.success) return false;
  return (await env.EVERYBODY.limit({ key: "all" })).success;
}

// The body as text, or null when it is longer than MAX_BODY.
async function readBody(request) {
  if (Number(request.headers.get("Content-Length")) > MAX_BODY) return null;
  const chunks = [];
  let size = 0;
  for await (const chunk of request.body ?? []) {
    size += chunk.byteLength;
    if (size > MAX_BODY) return null;
    chunks.push(chunk);
  }
  return new Blob(chunks).text();
}

async function postRecords(request, env) {
  const type = (request.headers.get("Content-Type") || "").split(";")[0].trim().toLowerCase();
  if (type !== "application/json") return reply(415);
  const body = await readBody(request);
  if (body === null) return reply(413);
  let records;
  try {
    const doc = JSON.parse(body);
    records = doc.records;
    if (Object.keys(doc).length !== 1 || !Array.isArray(records) || records.length < 1 || records.length > MAX_BATCH) {
      return reply(400);
    }
  } catch {
    return reply(400);
  }
  // Bad records are dropped, not refused: the client would resend the same batch forever.
  const good = records.filter(validRecord);
  if (good.length) {
    try {
      await env.DB.prepare("INSERT INTO records (day, body) SELECT ?1, value FROM json_each(?2)")
        .bind(today(), JSON.stringify(good))
        .run();
    } catch {
      return reply(503); // e.g. database full: the client keeps its records queued
    }
  }
  return reply(204);
}

async function getProfile(request, env) {
  const row = await env.DB.prepare("SELECT body FROM profile WHERE id = 1").first();
  if (!row) return reply(404);
  const bytes = new TextEncoder().encode(row.body);
  if (bytes.length > MAX_ENVELOPE) return reply(404);
  const hash = new Uint8Array(await crypto.subtle.digest("SHA-256", bytes));
  const etag = `"${[...hash.slice(0, 8)].map((b) => b.toString(16).padStart(2, "0")).join("")}"`;
  if (request.headers.get("If-None-Match") === etag) return reply(304);
  return reply(200, bytes, { "Content-Type": "application/json" });
}

// UTC day as YYYY-MM-DD, `back` days ago.
export const today = (back = 0) => new Date(Date.now() - back * 86400000).toISOString().slice(0, 10);

export default {
  async fetch(request, env) {
    const path = new URL(request.url).pathname;
    const route = { "/v1/records": ["POST", postRecords], "/v1/profile": ["GET", getProfile] }[path];
    if (!route || request.method !== route[0]) return reply(404);
    if (!(await allowed(request, env))) return reply(429, null, { "Retry-After": "600" });
    return route[1](request, env);
  },

  // Daily cron: drop records older than the retention in the published privacy terms.
  async scheduled(_event, env) {
    const days = Number(env.RETENTION_DAYS) || 90;
    await env.DB.prepare("DELETE FROM records WHERE day < ?1").bind(today(days - 1)).run();
  },
};
