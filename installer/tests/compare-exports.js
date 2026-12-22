// node compare-exports.js <a.dll> <b.dll>: do both files offer the same functions to Windhawk?
const fs = require('fs');
function exportsOf(f) {
  const d = fs.readFileSync(f), pe = d.readUInt32LE(0x3c), n = d.readUInt16LE(pe + 6), opt = pe + 24;
  const plus = d.readUInt16LE(opt) === 0x20b, sec = opt + d.readUInt16LE(pe + 20);
  const off = r => { for (let i = 0; i < n; i++) { const s = sec + 40 * i, va = d.readUInt32LE(s + 12); if (r >= va && r < va + d.readUInt32LE(s + 16)) return r - va + d.readUInt32LE(s + 20); } };
  const e = off(d.readUInt32LE(opt + (plus ? 112 : 96))), names = off(d.readUInt32LE(e + 32)), out = new Set();
  for (let i = 0; i < d.readUInt32LE(e + 24); i++) { const o = off(d.readUInt32LE(names + 4 * i)); out.add(d.toString('latin1', o, d.indexOf(0, o))); }
  return out;
}
const [a, b] = process.argv.slice(2).map(exportsOf), wh = s => [...s].filter(x => /Wh_Mod|WhMod/.test(x)).sort().join(' ');
console.log('exports', a.size, b.size, '| Windhawk entry points equal:', wh(a) === wh(b), '|', wh(a));
process.exitCode = wh(a) === wh(b) && wh(a) ? 0 : 1;
