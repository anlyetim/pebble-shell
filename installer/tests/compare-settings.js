// Compares the setup's settings reader with js-yaml, on every mod installed in Windhawk (read-only).
// node compare-settings.js <PebbleShellWindhawkInstaller.exe> <js-yaml folder> <empty work folder>
const fs = require('fs'), path = require('path'), { spawnSync } = require('child_process');
const [exe, yamlDir, work] = process.argv.slice(2).map(p => path.resolve(p));
const yaml = require(yamlDir);
const dir = path.join(process.env.ProgramData, 'Windhawk', 'ModsSource');
const flat = src => {                       // extractInitialSettingsForEngine, Windhawk 1.7.3
  const m = src.match(/^\/\/[ \t]+==WindhawkModSettings==[ \t]*$\s*\/\*\s*([\s\S]+?)\s*\*\/\s*^\/\/[ \t]+==\/WindhawkModSettings==[ \t]*$/m);
  const out = {}; if (!m) return out;
  const list = (l, pre) => l.forEach(o => { const k = Object.keys(o).filter(x => !x.startsWith('$'))[0]; val(o[k], (pre && pre + '.') + k); });
  const val = (v, k) => {
    if (typeof v === 'boolean') out[k] = v ? 1 : 0;
    else if (typeof v === 'number' || typeof v === 'string') out[k] = v;
    else if (typeof v[0] === 'number' || typeof v[0] === 'string') v.forEach((x, i) => val(x, `${k}[${i}]`));
    else if (Array.isArray(v[0])) v.forEach((x, i) => list(x, `${k}[${i}]`));
    else list(v, k);
  };
  list(yaml.load(m[1], { schema: yaml.JSON_SCHEMA }), '');
  return out;
};
let same = 0, refused = 0, wrong = 0;
for (const f of fs.readdirSync(dir).filter(f => f.endsWith('.wh.cpp'))) {
  const src = fs.readFileSync(path.join(dir, f), 'utf8').replace(/^(\/\/\s+@id\s+)\S+/m, '$1pebble-shell');
  const file = path.join(work, 'x.wh.cpp'); fs.writeFileSync(file, src);
  const r = spawnSync(exe, ['--dry-run', `--test-root=${work}\\none`, '--test-reg=none', `--test-source=${file}`], { encoding: 'utf8' });
  const want = Object.entries(flat(src)).map(([k, v]) => `   + ${k} = ${typeof v === 'number' ? v >>> 0 : `"${v}"`}`).join('\n');
  if (r.status) { refused++; console.log('REFUSED', f, r.stdout.trim()); continue; }
  const got = (r.stdout.replace(/\r\n/g, '\n').match(/5\. Settings:[^\n]*\n([\s\S]*?)\n7\. Include/) || r.stdout.match(/()/))[1] || '';
  if (got === want) same++; else { wrong++; const a = got.split('\n'), b = want.split('\n'); const i = b.findIndex((x, i) => x !== a[i]); console.log('DIFFERENT', f, '\n  got ', a[i], '\n  want', b[i]); }
}
console.log({ same, refused, wrong });
process.exitCode = wrong ? 1 : 0;
