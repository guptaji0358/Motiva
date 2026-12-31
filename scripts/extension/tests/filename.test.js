// Run: node --test scripts/extension/tests
// Checks how the extension picks a file name for a fetched file
// (Content-Disposition, then the URL's last segment; never generic names).
const test = require('node:test');
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const src = fs.readFileSync(path.join(__dirname, '../background.js'), 'utf8');
// Pull out only the pure helpers; the rest of background.js needs Chrome APIs.
const start = src.indexOf('function nameFromUrl');
const end = src.indexOf('async function sendChunk');
const ctx = { URL, decodeURIComponent };
vm.createContext(ctx);
vm.runInContext(src.slice(start, end) + '\nthis.pickFileName = pickFileName; this.nameFromDisposition = nameFromDisposition;', ctx);

test('Content-Disposition filename= (quoted and bare)', () => {
  assert.strictEqual(ctx.nameFromDisposition('attachment; filename="product_photo.png"'), 'product_photo.png');
  assert.strictEqual(ctx.nameFromDisposition('inline; filename=wallpaper_4k.jpg'), 'wallpaper_4k.jpg');
});

test('Content-Disposition RFC 5987 filename* wins and is decoded', () => {
  assert.strictEqual(
    ctx.nameFromDisposition("attachment; filename=\"x.png\"; filename*=UTF-8''%C3%A9t%C3%A9%20pic.png"),
    'été pic.png'
  );
});

test('URL pathname with encoded name and query string', () => {
  assert.strictEqual(ctx.pickFileName('', 'https://cdn.example.com/a/profile%20picture.webp?w=800&sig=1'), 'profile picture.webp');
});

test('generic URL segments are not used as names', () => {
  assert.strictEqual(ctx.pickFileName('', 'https://encrypted-tbn0.gstatic.com/images?q=tbn:abc'), '');
  assert.strictEqual(ctx.pickFileName('', 'https://site.example/image.png'), '');
});

test('server name is preferred over the URL', () => {
  assert.strictEqual(ctx.pickFileName('attachment; filename="real.gif"', 'https://h.example/x/other.jpg'), 'real.gif');
});

test('no usable name gives empty string (caller falls back)', () => {
  assert.strictEqual(ctx.pickFileName('', 'https://h.example/'), '');
  assert.strictEqual(ctx.pickFileName(null, 'https://h.example/abc123'), '');
});

test('path traversal in disposition is returned raw; Motiva strips folders', () => {
  // Sanitizing is done natively (WebMediaName::sanitized); here we only confirm no crash.
  assert.strictEqual(typeof ctx.pickFileName('attachment; filename="../../x.png"', ''), 'string');
});
