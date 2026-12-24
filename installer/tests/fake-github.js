// A stand-in for https://github.com/anlyetim/pebble-shell on 127.0.0.1, for update-tests.ps1.
//   node fake-github.js <config.json> <port file> <request log>
// config.json is read again for every request: { "tag": "v9.9.9", "mode": "ok", "folder": "..." }
// mode: ok | slow (never answers) | wronghash | broken (the file stops half way) | badtag | slowfile
'use strict';
const http = require('http'), fs = require('fs'), path = require('path'), crypto = require('crypto');
const [config, portFile, logFile] = process.argv.slice(2);
const base = '/anlyetim/pebble-shell';
const file = 'PebbleShellWindhawkInstaller.exe';

const server = http.createServer((req, res) => {
  const c = JSON.parse(fs.readFileSync(config, 'utf8'));
  fs.appendFileSync(logFile, `${req.method} ${req.url} ua=${req.headers['user-agent'] || ''} cookie=${req.headers.cookie ? 'yes' : 'no'}\n`);
  const here = `http://127.0.0.1:${server.address().port}`;
  if (c.mode === 'slow') return;  // no answer at all
  if (c.mode === "late" && !req.headers["x-late"]) { req.headers["x-late"] = 1; return setTimeout(() => server.emit("request", req, res), 2500); }
  if (req.url === `${base}/releases/latest`) {
    const tag = c.mode === 'badtag' ? 'nightly' : c.tag;
    res.writeHead(302, { Location: `${here}${base}/releases/tag/${tag}` });
    return res.end();
  }
  const dl = `${base}/releases/download/${c.tag}/`;
  if (req.url.startsWith(dl)) {  // GitHub sends downloads on to its file storage
    res.writeHead(302, { Location: `${here}/storage/${req.url.slice(dl.length)}` });
    return res.end();
  }
  if (req.url === `/storage/${file}`) {
    const data = fs.readFileSync(path.join(c.folder, file));
    res.writeHead(200, { 'Content-Length': data.length, 'Content-Type': 'application/octet-stream' });
    if (c.mode === 'broken') { res.write(data.subarray(0, data.length >> 1)); return setTimeout(() => res.destroy(), 200); }
    if (c.mode === "slowfile") {  // about four seconds, for the pictures
      let i = 0;
      const step = () => { const a = (data.length * i) / 40 | 0, b = (data.length * (i + 1)) / 40 | 0; res.write(data.subarray(a, b)); if (++i < 40) setTimeout(step, 100); else res.end(); };
      return step();
    }
    return res.end(data);
  }
  if (req.url === '/storage/SHA256SUMS.txt') {
    const data = fs.readFileSync(path.join(c.folder, file));
    const sum = c.mode === 'wronghash' ? '0'.repeat(64) : crypto.createHash('sha256').update(data).digest('hex');
    const text = `${'1'.repeat(64)}  PebbleShell.exe\n${sum}  ${file}\n`;
    res.writeHead(200, { 'Content-Length': Buffer.byteLength(text) });
    return res.end(text);
  }
  res.writeHead(404);
  res.end();
});
server.listen(0, "127.0.0.1", () => fs.writeFileSync(portFile, String(server.address().port)));
