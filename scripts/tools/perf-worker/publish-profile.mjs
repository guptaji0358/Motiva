// Turns a signed envelope from ../perf-server/sign_profile.py into SQL that publishes it:
//   node publish-profile.mjs profile.json > profile.sql
import { readFileSync } from "node:fs";

const body = readFileSync(process.argv[2]);
const envelope = JSON.parse(body.toString("utf8"));
if (body.length > 64 * 1024 || !envelope.payload || !envelope.signature) {
  console.error("not a signed profile envelope");
  process.exit(1);
}
// Hex keeps the bytes exact and needs no quoting.
console.log(`INSERT OR REPLACE INTO profile (id, body) VALUES (1, CAST(X'${body.toString("hex")}' AS TEXT));`);
