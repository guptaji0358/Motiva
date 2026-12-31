// Motiva browser extension - service worker.
//
// Talks to the Motiva desktop app through Chrome Native Messaging: the
// browser starts MotivaBrowserHost.exe (registered by Motiva's Settings),
// which relays each JSON message to the running Motiva window and relays the
// replies back. Every request carries an `id`; the matching reply echoes it.
//
// Getting media to Motiva ("both, with fallback"):
//   1. The browser fetches the file itself (it has the user's cookies and
//      logins, so it works on more sites) and streams it to Motiva in chunks.
//   2. If that fails, Motiva is given the URL and downloads it itself.
// Either way Motiva stores the file in its own cache folder and uses that
// cached file for the in-app preview, playlists and the desktop wallpaper.

const HOST_NAME = 'com.motiva.browser';
const CHUNK_BYTES = 384 * 1024;
const MAX_BYTES = 2 * 1024 * 1024 * 1024; // matches the limit enforced by Motiva
const CALL_TIMEOUT_MS = 10 * 60 * 1000; // a download inside Motiva can take a while
const MEDIA_IDLE_TIMEOUT_MS = 2 * 60 * 1000; // final 'media' reply; restarted by each progress update

let port = null;
let nextId = 1;
const pending = new Map();

function connectHost() {
  if (port) return port;
  const p = chrome.runtime.connectNative(HOST_NAME);
  p.onMessage.addListener((msg) => {
    const entry = pending.get(msg && msg.id);
    if (!entry) return; // late/duplicate reply for a request that already finished: ignored
    if (msg.progress) {
      // A status update, not the result: keep waiting, but restart the idle timer.
      entry.restart();
      if (entry.onProgress) entry.onProgress(msg.progress);
      return;
    }
    pending.delete(msg.id);
    clearTimeout(entry.timer);
    entry.resolve(msg);
  });
  p.onDisconnect.addListener(() => {
    const reason = (chrome.runtime.lastError && chrome.runtime.lastError.message) || 'Disconnected';
    if (port === p) port = null;
    for (const [id, entry] of pending) {
      clearTimeout(entry.timer);
      entry.reject(new Error(reason));
      pending.delete(id);
    }
  });
  port = p;
  return p;
}

function call(message, timeoutMs = 30000, onProgress = null) {
  return new Promise((resolve, reject) => {
    const id = nextId++;
    const limit = Math.min(timeoutMs, CALL_TIMEOUT_MS);
    const onTimeout = () => {
      pending.delete(id);
      reject(new Error('Motiva did not answer in time'));
    };
    const entry = { resolve, reject, onProgress, timer: setTimeout(onTimeout, limit) };
    entry.restart = () => {
      clearTimeout(entry.timer);
      entry.timer = setTimeout(onTimeout, limit);
    };
    const timer = entry.timer;
    pending.set(id, entry);
    try {
      connectHost().postMessage({ ...message, id });
    } catch (e) {
      pending.delete(id);
      clearTimeout(timer);
      reject(e);
    }
  });
}

// ---------------------------------------------------------------- helpers

function toast(tabId, text, level) {
  if (tabId == null || tabId < 0) return;
  chrome.tabs.sendMessage(tabId, { type: 'toast', text, level: level || 'info' }, { frameId: 0 }).catch(() => {});
}

function friendlyError(e) {
  const m = (e && e.message) || String(e);
  if (/native messaging host not found|Specified native messaging host not found/i.test(m)) {
    return 'Motiva helper is not installed. Turn on "Browser extension" in Motiva > Settings > Integration.';
  }
  if (/Access to the specified native messaging host is forbidden/i.test(m)) {
    return 'Motiva helper does not allow this extension. Re-enable the browser extension in Motiva settings.';
  }
  if (/did not answer in time/i.test(m)) {
    return 'Motiva did not confirm in time - it may still finish. Check your desktop.';
  }
  return m;
}

function bytesToBase64(bytes) {
  let binary = '';
  for (let i = 0; i < bytes.length; i += 0x8000) {
    binary += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
  }
  return btoa(binary);
}

function newUploadId() {
  const a = new Uint8Array(12);
  crypto.getRandomValues(a);
  return Array.from(a, (b) => b.toString(16).padStart(2, '0')).join('');
}

function nameFromUrl(url) {
  try {
    const last = new URL(url).pathname.split('/').filter(Boolean).pop() || '';
    return decodeURIComponent(last);
  } catch (e) {
    return '';
  }
}

// Content-Disposition: prefers RFC 5987 filename*=UTF-8''... over filename="...".
// Returns '' when absent or unparsable. Motiva sanitizes the result again.
function nameFromDisposition(header) {
  if (!header) return '';
  const star = /filename\*\s*=\s*([^']*)'[^']*'([^;]+)/i.exec(header);
  if (star) {
    try {
      return decodeURIComponent(star[2].trim().replace(/^"|"$/g, ''));
    } catch (e) { /* fall through */ }
  }
  const plain = /filename\s*=\s*("([^"]*)"|[^;]+)/i.exec(header);
  if (plain) return (plain[2] !== undefined ? plain[2] : plain[1]).trim();
  return '';
}

// URL segments that are never a file name (CDN and search endpoints).
const GENERIC_URL_NAMES = /^(images?|img|image-?proxy|imgres|media|file|files|download|get|view|content|index|photo|thumb|thumbnail|blob|resize|render|preview|asset|data)$/i;

// Best file name for a fetched file: server-declared name, then the URL's
// last segment when it looks like a real name (has an extension, not generic).
// Never the page title. Returns '' when nothing usable is found.
function pickFileName(disposition, src) {
  const fromServer = nameFromDisposition(disposition);
  if (fromServer) return fromServer;
  const fromUrl = nameFromUrl(src);
  if (fromUrl && /\.[A-Za-z0-9]{2,5}$/.test(fromUrl) && !GENERIC_URL_NAMES.test(fromUrl.replace(/\.[^.]*$/, ''))) {
    return fromUrl;
  }
  return '';
}

async function sendChunk(uploadId, seq, bytes) {
  // Generous timeout: when Motiva has to be started, its first answer comes after its (slow) cold start.
  const reply = await call({ type: 'chunk', uploadId, seq, data: bytesToBase64(bytes) }, 180000);
  if (!reply.ok) throw new Error(reply.error || 'Motiva rejected the data');
}

// Step 1 of the fallback chain: the browser downloads the file and streams it
// to Motiva. Returns { uploadId, mime, name } or throws.
// Pictures Motiva can decode as-is. Anything else the browser can show (AVIF,
// HEIC, JXL, SVG, or a missing/odd content type) is re-encoded as WebP here,
// because many sites serve those and Motiva's image plugins do not read them.
const NATIVE_IMAGE = /^image\/(jpeg|jpg|png|webp|bmp|gif|tiff)$/;

async function uploadConvertedImage(resp, src) {
  const bitmap = await createImageBitmap(await resp.blob());
  try {
    const canvas = new OffscreenCanvas(bitmap.width, bitmap.height);
    canvas.getContext('2d').drawImage(bitmap, 0, 0);
    const out = await canvas.convertToBlob({ type: 'image/webp', quality: 0.95 });
    const bytes = new Uint8Array(await out.arrayBuffer());
    const uploadId = newUploadId();
    try {
      for (let seq = 0, off = 0; off < bytes.length; seq++, off += CHUNK_BYTES) {
        await sendChunk(uploadId, seq, bytes.subarray(off, off + CHUNK_BYTES));
      }
    } catch (e) {
      call({ type: 'abort', uploadId }).catch(() => {});
      throw e;
    }
    const picked = pickFileName(resp.headers.get('content-disposition'), src);
    const base = picked.replace(/\.[^.]*$/, '') || 'web-image';
    return { uploadId, mime: 'image/webp', name: base + '.webp' };
  } finally {
    bitmap.close();
  }
}

async function uploadViaBrowser(src, kind) {
  const resp = await fetch(src, { credentials: 'include', cache: 'force-cache' });
  if (!resp.ok) throw new Error('HTTP ' + resp.status);
  const mime = (resp.headers.get('content-type') || '').split(';')[0].trim().toLowerCase();
  if (/mpegurl|dash\+xml|^text\//.test(mime)) {
    throw new Error('This is a streaming or web-page address, not a media file');
  }
  const length = Number(resp.headers.get('content-length') || 0);
  if (length > MAX_BYTES) throw new Error('File is larger than 2 GB');
  if (!mime.startsWith('video/') && !NATIVE_IMAGE.test(mime) && (kind === 'image' || mime.startsWith('image/'))) {
    return uploadConvertedImage(resp, src);
  }

  const uploadId = newUploadId();
  const reader = resp.body.getReader();
  let pendingParts = [];
  let pendingSize = 0;
  let seq = 0;
  let total = 0;

  const flush = async () => {
    if (!pendingSize) return;
    const merged = new Uint8Array(pendingSize);
    let offset = 0;
    for (const part of pendingParts) {
      merged.set(part, offset);
      offset += part.length;
    }
    pendingParts = [];
    pendingSize = 0;
    await sendChunk(uploadId, seq++, merged);
  };

  try {
    for (;;) {
      const { done, value } = await reader.read();
      if (done) break;
      total += value.length;
      if (total > MAX_BYTES) throw new Error('File is larger than 2 GB');
      pendingParts.push(value);
      pendingSize += value.length;
      if (pendingSize >= CHUNK_BYTES) await flush();
    }
    await flush();
  } catch (e) {
    reader.cancel().catch(() => {});
    call({ type: 'abort', uploadId }).catch(() => {});
    throw e;
  }
  if (total === 0) {
    call({ type: 'abort', uploadId }).catch(() => {});
    throw new Error('The file was empty');
  }
  return { uploadId, mime, name: pickFileName(resp.headers.get('content-disposition'), src) };
}

// blob:/data: addresses only exist inside the page that made them, so that
// page's content script reads them and relays the chunks through us.
async function uploadViaPage(tabId, frameId, src) {
  const uploadId = newUploadId();
  const reply = await chrome.tabs.sendMessage(tabId, { type: 'uploadLocalUrl', url: src, uploadId }, { frameId });
  if (!reply || !reply.ok) {
    call({ type: 'abort', uploadId }).catch(() => {});
    throw new Error((reply && reply.error) || 'The page did not return the file');
  }
  return { uploadId, mime: reply.mime || '', name: reply.name || '' };
}

// Requests currently in flight, keyed by what they do, so a repeated click on
// the same item cannot start a second upload.
const inflight = new Set();

async function sendMedia({ action, playlistId, src, pageUrl, kind, tabId, frameId }) {
  const labels = { wallpaper: 'Set as wallpaper', playlist: 'Add to playlist', cache: 'Save to cache' };
  const key = action + '|' + (playlistId || 0) + '|' + src;
  if (inflight.has(key)) {
    toast(tabId, 'Motiva: already working on this (' + labels[action] + ')', 'pending');
    return;
  }
  inflight.add(key);
  // Timing: ms since the click reached the worker. Visible in the service worker console.
  const t0 = performance.now();
  const mark = (stage) => console.info('[Motiva timing] ' + labels[action] + ' ' + stage + ' t=' + Math.round(performance.now() - t0) + 'ms');
  let finished = false; // exactly one final toast per request
  const finish = (text, level) => {
    if (finished) return;
    finished = true;
    toast(tabId, text, level);
  };
  // Status updates are shown only for real acknowledgements from Motiva.
  const onProgress = (stage) => {
    mark('progress:' + stage);
    if (finished) return;
    if (stage === 'received') toast(tabId, 'Motiva: received the request…', 'pending');
    else if (stage === 'applying') toast(tabId, 'Motiva: ' + (action === 'playlist' ? 'adding to the playlist…' : 'applying the wallpaper…'), 'pending');
  };

  toast(tabId, 'Motiva: sending… (' + labels[action] + ')', 'pending');
  mark('start');
  call({ type: 'ping' }, 5000)
    .then((r) => {
      if (r && r.ok && !r.appRunning && !finished) toast(tabId, 'Motiva is starting - the first request can take a minute…', 'pending');
    })
    .catch(() => {});
  try {
    let upload = null;
    if (/^(blob|data):/i.test(src)) {
      upload = await uploadViaPage(tabId, frameId || 0, src);
    } else if (/^https?:/i.test(src)) {
      try {
        upload = await uploadViaBrowser(src, kind);
      } catch (e) {
        console.warn('Browser fetch failed, asking Motiva to download instead:', e);
      }
    } else {
      throw new Error('Unsupported address type');
    }
    mark(upload ? 'uploaded' : 'upload skipped (Motiva downloads)');
    const reply = await call(
      {
        type: 'media',
        action,
        playlistId: playlistId || 0,
        url: /^https?:/i.test(src) ? src : '',
        pageUrl: pageUrl || '',
        kind: kind || '',
        uploadId: upload ? upload.uploadId : '',
        mime: upload ? upload.mime : '',
        name: upload ? upload.name : pickFileName('', src),
      },
      MEDIA_IDLE_TIMEOUT_MS,
      onProgress
    );
    mark('final reply ok=' + !!reply.ok);
    // Success is shown only for Motiva's final confirmation (for a wallpaper:
    // after it was verified on the desktop), never for "request sent".
    if (!reply.ok) throw new Error(reply.error || 'Motiva could not use this file');
    finish(reply.message || 'Motiva: done', 'ok');
    refreshPlaylists();
  } catch (e) {
    mark('failed: ' + ((e && e.message) || e));
    finish('Motiva: ' + friendlyError(e), 'error');
  } finally {
    inflight.delete(key);
  }
}

// ------------------------------------------------------------ playlists

let lastPlaylistRefresh = 0;
let menuBuild = Promise.resolve();

async function storedPlaylists() {
  const data = await chrome.storage.local.get('playlists');
  return Array.isArray(data.playlists) ? data.playlists : [];
}

async function refreshPlaylists(force) {
  const now = Date.now();
  if (!force && now - lastPlaylistRefresh < 30000) return;
  lastPlaylistRefresh = now;
  try {
    const reply = await call({ type: 'playlists' }, 8000);
    if (reply.ok && Array.isArray(reply.playlists)) {
      const before = JSON.stringify(await storedPlaylists());
      if (before !== JSON.stringify(reply.playlists)) {
        await chrome.storage.local.set({ playlists: reply.playlists });
        rebuildMenus();
      }
    }
    // "not running": keep the last known list; Motiva is started on demand.
  } catch (e) {
    // Helper not installed yet - nothing to refresh.
  }
}

function rebuildMenus() {
  menuBuild = menuBuild.then(async () => {
    const playlists = await storedPlaylists();
    await chrome.contextMenus.removeAll();
    const media = ['image', 'video'];
    chrome.contextMenus.create({ id: 'motiva', title: 'Motiva', contexts: media });
    chrome.contextMenus.create({ id: 'wallpaper', parentId: 'motiva', title: 'Set as wallpaper', contexts: media });
    chrome.contextMenus.create({ id: 'playlist', parentId: 'motiva', title: 'Add to playlist', contexts: media });
    for (const pl of playlists) {
      const contexts = [];
      if (pl.type === 'image' || pl.type === 'mixed') contexts.push('image');
      if (pl.type === 'video' || pl.type === 'mixed') contexts.push('video');
      if (!contexts.length) continue;
      chrome.contextMenus.create({
        id: 'pl:' + pl.id,
        parentId: 'playlist',
        title: pl.name || 'Playlist ' + pl.id,
        contexts,
      });
    }
    chrome.contextMenus.create({ id: 'pl:new', parentId: 'playlist', title: 'New playlist…', contexts: media });
    chrome.contextMenus.create({ id: 'cache', parentId: 'motiva', title: 'Save to Motiva cache', contexts: media });
  }).catch((e) => console.warn('Menu build failed', e));
  return menuBuild;
}

chrome.contextMenus.onClicked.addListener((info, tab) => {
  const id = String(info.menuItemId);
  const src = info.srcUrl || info.linkUrl;
  if (!src || !tab) return;
  const args = {
    src,
    pageUrl: info.frameUrl || info.pageUrl || tab.url || '',
    kind: info.mediaType === 'video' ? 'video' : 'image',
    tabId: tab.id,
    frameId: info.frameId || 0,
  };
  if (id === 'wallpaper') sendMedia({ ...args, action: 'wallpaper' });
  else if (id === 'cache') sendMedia({ ...args, action: 'cache' });
  else if (id === 'pl:new') sendMedia({ ...args, action: 'playlist', playlistId: 0 });
  else if (id.startsWith('pl:')) sendMedia({ ...args, action: 'playlist', playlistId: Number(id.slice(3)) });
});

// -------------------------------------------------------- page messages

chrome.runtime.onMessage.addListener((msg, sender, sendResponse) => {
  if (!msg || !msg.type) return false;
  if (msg.type === 'ctxCompat') {
    chrome.contextMenus.update('motiva', { visible: !!msg.compatible }).catch(() => {});
    return false;
  }
  if (msg.type === 'getPlaylists') {
    storedPlaylists().then((playlists) => sendResponse({ playlists }));
    refreshPlaylists();
    return true;
  }
  if (msg.type === 'send') {
    sendMedia({
      action: msg.action,
      playlistId: msg.playlistId,
      src: msg.src,
      pageUrl: msg.pageUrl,
      kind: msg.kind,
      tabId: sender.tab && sender.tab.id,
      frameId: sender.frameId,
    });
    sendResponse({ ok: true });
    return false;
  }
  if (msg.type === 'relayChunk') {
    sendChunk(msg.uploadId, msg.seq, Uint8Array.from(atob(msg.data), (c) => c.charCodeAt(0)))
      .then(() => sendResponse({ ok: true }))
      .catch((e) => sendResponse({ ok: false, error: e.message }));
    return true;
  }
  if (msg.type === 'status') {
    call({ type: 'ping' }, 5000)
      .then((r) => sendResponse({ connected: !!r.ok, appRunning: !!r.appRunning, version: r.version || '' }))
      .catch((e) => sendResponse({ connected: false, error: friendlyError(e) }));
    return true;
  }
  return false;
});

chrome.runtime.onInstalled.addListener(() => {
  rebuildMenus().then(() => refreshPlaylists(true));
});
chrome.runtime.onStartup.addListener(() => {
  rebuildMenus().then(() => refreshPlaylists(true));
});
chrome.tabs.onActivated.addListener(() => refreshPlaylists());

// The 'motiva' right-click entry may have been hidden for an incompatible
// image. Pages without the content script never reset it, so show it again
// whenever the user switches tab or a page starts loading.
chrome.tabs.onActivated.addListener(() => chrome.contextMenus.update('motiva', { visible: true }).catch(() => {}));
chrome.tabs.onUpdated.addListener((id, info) => {
  if (info.status === 'loading') chrome.contextMenus.update('motiva', { visible: true }).catch(() => {});
});
