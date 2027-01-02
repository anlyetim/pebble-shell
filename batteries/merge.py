"""Puts the battery drivers of BatteryHub (github.com/krisgfx9/Wireless-Device-Battery-Monitor, GPL-3.0) into
pebble-shell.wh.cpp, because a Windhawk mod is one file. Replaces what is between the two marks there.

    git clone https://github.com/krisgfx9/Wireless-Device-Battery-Monitor
    python -I batteries/merge.py Wireless-Device-Battery-Monitor

Every source file keeps its own names: what it keeps to itself goes into a namespace f_<file>, what the headers declare
stays in the namespace around it. Only the Windows half is taken over. Left out: the app itself (its window, history,
music and volume parts) and hid_listener.cpp, whose open reads Windows can take for input, so that the display stays on.
"""
import re, subprocess, sys
from pathlib import Path

ROOT = Path(sys.argv[1]) / 'src'
MOD = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parent.parent / 'pebble-shell.wh.cpp'
FROM, TO = '// ==== BatteryHub: begin', '// ==== BatteryHub: end\n'
# Headers of the app that the drivers need, besides their own.
EXTRA_HEADERS = ['devices.h', 'hid.h', 'reading_freshness.h', 'battery_state.h',
                 'refresh_policy.h', 'voltage_charge.h', 'coarse_level.h', 'headset_settings.h', 'platform_compat.h']
SKIP = {'report.h', 'battery_history.h', 'device_prefs.h',   # answered by the shell instead
        'hid_listener.h', 'event_source.h', 'drivers/event_decoders.h', 'drivers/event_decoders.cpp', 'drivers/logitech_events.cpp', 'drivers/hidpp_events.h'}
# Text of the app that means something else here. Each must be there exactly once.
CHANGES = {
    # Built as 32-bit code here, where a thread's function has another calling convention than a plain one.
    'drivers/jbl_speaker.cpp': [('[](LPVOID) -> DWORD {', '[](LPVOID) WINAPI -> DWORD {')],
    'drivers/logitech_g435_jieli.cpp': [('L"Software\\\\WirelessBattery\\\\G435"', 'L"Software\\\\PebbleShell\\\\Batteries\\\\G435"')],
    # Only for headphones that are connected: the others are not shown, and the watcher then runs all the time.
    'drivers/generic.cpp': [('if (!huawei && s.kind == DeviceKind::Headset &&', 'if (!huawei && online && s.kind == DeviceKind::Headset &&')],
    # The listener hears every Bluetooth device around, which costs a few percent of a processor core. There it runs from the first
    # need on; here only while the devices are asked and a little longer (see Main), unless a driver waits for a broadcast.
    'drivers/ble_adverts.h': [('void BleWantActiveScan();', '''void BleWantActiveScan();
// The listener goes on after this round of questions as well: someone waits for a broadcast.
void BleKeepListening();
bool BleListening();
// The end of a round, or of everything: stops the listener. EnsureBleWatcher starts it again.
void BleRest(bool all);''')],
    'drivers/ble_adverts.cpp': [('enum { kWatcherStopped = 3,', 'enum { kWatcherStarted = 1, kWatcherStopped = 3,'),
        ('bool g_activeWanted = false;', 'bool g_keep = false;          // see BleKeepListening\nbool g_activeWanted = false;'),
        ('void BleWantActiveScan() { g_activeWanted = true; }', '''void BleWantActiveScan() { g_activeWanted = g_keep = true; }
void BleKeepListening() { g_keep = true; }
bool BleListening() {
    INT32 st = kWatcherStopped;
    return g_watcher && SUCCEEDED(g_watcher->get_Status(&st)) && st == kWatcherStarted;
}
void BleRest(bool all) {
    if ((all || !g_keep) && BleListening()) g_watcher->Stop();
    g_keep = false;
}''')],
    'drivers/marshall.cpp': [('                EnsureBleWatcher();\n', '                BleKeepListening();\n                EnsureBleWatcher();\n')],
    # Only AirPods that are connected: paired ones that are not here kept the listener on for good.
    'drivers/airpods.cpp': [('''        airpods_aap::Snapshot snap;
        if (!(d.connected && d.addr''', '''        airpods_aap::Snapshot snap;
        if (!d.connected) continue;
        if (!(d.connected && d.addr''')],
    'drivers/autodetect.cpp': [('std::wstring(appdata) + L"\\\\WirelessBattery"', 'std::wstring(appdata) + L"\\\\PebbleShell"')],
}


def windows_only(text):
    """Answers the #if's about the system, drops the other half. Other conditions stay."""
    out, stack = [], []   # stack: [ours, keeping]
    for line in text.split('\n'):
        d = re.match(r'\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b\s*(.*)', line)
        if d:
            what, rest = d.group(1), re.sub(r'\s*//.*', '', d.group(2)).strip()
            if what in ('if', 'ifdef', 'ifndef'):
                ours = rest in ('_WIN32', '_MSC_VER') and what != 'if'
                stack.append([ours, (what == 'ifdef') == (rest == '_WIN32') if ours else True])
                if ours: continue
            elif what == 'else' and stack[-1][0]:
                stack[-1][1] = not stack[-1][1]
                continue
            elif what == 'elif' and stack[-1][0]:
                raise SystemExit('#elif after a system check')
            elif what == 'endif':
                if stack.pop()[0]: continue
        if all(k for _, k in stack): out.append(line)
    assert not stack
    return '\n'.join(out)


def skip_literal(t, i):
    """The end of the comment, string or character that starts at i, or i."""
    if t.startswith('//', i):
        e = t.find('\n', i)
        return len(t) if e < 0 else e
    if t.startswith('/*', i): return t.index('*/', i) + 2
    raw = re.compile(r'(?:L|u8|u|U)?R"([^()\\ ]{0,16})\(').match(t, i)
    if raw and not (i and (t[i - 1].isalnum() or t[i - 1] == '_')): return t.index(')' + raw.group(1) + '"', raw.end()) + len(raw.group(1)) + 2
    if t[i] == '"' or (t[i] == "'" and not (i and t[i - 1].isalnum() and t[i - 1] not in 'LuU8')):
        q, j = t[i], i + 1
        while t[j] != q: j += 2 if t[j] == '\\' else 1
        return j + 1
    return i


def bare(t):
    """The text without comments and with empty literals, same length."""
    out, i = [], 0
    while i < len(t):
        e = skip_literal(t, i)
        if e > i:
            out.append(re.sub(r'[^\n]', ' ', t[i:e]))
            i = e
        else:
            out.append(t[i])
            i += 1
    return ''.join(out)


def chunks(t):
    """The declarations at the top of a file: (kind, text, name, body). body: where the first brace opens."""
    b, i, n = bare(t), 0, len(t)
    while i < n:
        if b[i].isspace():
            j = i
            while j < n and b[j].isspace(): j += 1
            yield 'gap', t[i:j], '', 0
            i = j
            continue
        if b[i] == '#':
            j = i
            while True:
                j = t.find('\n', j)
                if j < 0: j = n
                if j < n and t[j - 1] == '\\': j += 1; continue
                break
            yield 'pp', t[i:j], '', 0
            i = j
            continue
        depth, j, body = 0, i, -1
        while True:
            c = b[j]
            if c in '([{':
                if c == '{' and depth == 0 and body < 0:
                    body = j
                    head = b[i:j].strip()
                    kind = ('ns' if re.match(r'(inline\s+)?namespace\b', head) else
                            'type' if re.match(r'(template\s*<[^{]*>\s*)?(typedef\s+)?(struct|class|enum|union)\b', head) else
                            'var' if '=' in re.sub(r'operator\s*\S+|\([^()]*\)', '', head) or '(' not in head else 'fn')
                depth += 1
            elif c in ')]}':
                depth -= 1
                if c == '}' and depth == 0 and body >= 0 and kind in ('ns', 'fn'): j += 1; break
            elif c == ';' and depth == 0:
                if body < 0: kind, head = 'decl', b[i:j].strip()
                j += 1
                break
            j += 1
        name = ''
        if kind in ('fn', 'decl'):
            m = re.search(r'((?:\w+\s*::\s*)*~?\w+)\s*\(', re.sub(r'__declspec\([^)]*\)', '', head))
            name = re.sub(r'\s', '', m.group(1)) if m else ''
        elif kind == 'ns':
            m = re.search(r'namespace\s+([\w:]+)', head)
            name = m.group(1) if m else ''
        elif kind == 'type':
            m = re.search(r'(?:struct|class|enum|union)\s+(?:class\s+)?([\w:]+)', head)
            name = m.group(1) if m else ''
        yield kind, t[i:j], name, body - i
        i = j


def read(name):
    t = (ROOT / name).read_text(encoding='utf-8-sig').replace('\r\n', '\n')
    for old, new in CHANGES.get(name, []):
        if t.count(old) != 1: raise SystemExit(f'{name}: {old} is there {t.count(old)} times')
        t = t.replace(old, new)
    return windows_only(t)


system, shared, spaces, types = [], set(), set(), set()
QUOTED = re.compile(r'^\s*#\s*include\s*"([^"]+)".*$', re.M)
ANGLED = re.compile(r'^\s*#\s*include\s*<([^>]+)>.*$', re.M)


def strip(t, name):
    for m in ANGLED.finditer(t):
        if m.group(1) not in system: system.append(m.group(1))
    t = ANGLED.sub('', t)
    t = re.sub(r'^\s*#\s*pragma once.*$', '', t, flags=re.M)

    def inline(m):   # a table that is part of a file
        if not m.group(1).endswith('.inc'): return ''
        return (ROOT / name).parent.joinpath(m.group(1)).read_text(encoding='utf-8-sig').replace('\r\n', '\n').rstrip()
    return re.sub(r'extern "C" \{\s*\}', '', QUOTED.sub(inline, t))


def tidy(t): return re.sub(r'\n{3,}', '\n\n', re.sub(r'[ \t]+$', '', t, flags=re.M)).strip('\n')


out, done = [], set()


def header(name):
    if name in done or name in SKIP: return
    done.add(name)
    raw = read(name)
    for m in QUOTED.finditer(raw):
        if m.group(1).endswith('.h'): header((ROOT / name).parent.joinpath(m.group(1)).resolve().relative_to(ROOT.resolve()).as_posix())
    t = strip(raw, name)
    for kind, text, n, body in chunks(t):
        if kind == 'decl' and n: shared.add(n)
        if kind == 'ns': spaces.add(n)
        if kind == 'type': types.add(n)
    out.append(f'// ---- {name}\n{tidy(t)}\n')


ns = lambda name: 'f_' + Path(name).stem
globals_ = []


def source(name):
    raw = read(name)
    t, f = strip(raw, name), ns(name)
    parts, own, opened = [], None, False

    def put(text, inside):
        nonlocal own, opened
        if own is not None and own != inside: parts.append(f'\n}}  // {f}\n' if own else '')
        if inside and not own: parts.append(f'\nnamespace {f} {{\n')
        opened = opened or inside
        own = inside
        parts.append(text)

    pending = ''
    for kind, text, n, body in chunks(t):
        if kind == 'gap': pending += text; continue
        if kind == 'pp':
            put(pending + text, bool(own)); pending = ''
            continue
        head = n.split('::')[0]
        if kind == 'ns' and n == 'ABI':
            globals_.append(text); pending = ''
            continue
        if kind == 'ns' and n == '':   # what the file keeps to itself
            inner = text[body + 1:text.rindex('}')]
            put(pending + inner, True)
        elif kind == 'ns' and n in spaces:
            put(pending + text[:body + 1] + (f' using namespace {f};' if opened else '') + text[body + 1:], False)
        elif kind == 'fn' and not re.match(r'\s*static\b', bare(text)) and (n in shared or ('::' in n and head in types)):
            put(pending + text[:body + 1] + (f' using namespace {f};' if opened else '') + text[body + 1:], False)
        elif kind == 'type' and '::' in n and head in types:
            put(pending + text, False)
        else:
            put(pending + text, True)
        pending = ''
    if own: parts.append(f'\n}}  // {f}\n')
    text = tidy(''.join(parts))
    out.append(f'// ---- {name}\n{text}\n')


for h in EXTRA_HEADERS: header(h)
for h in sorted(p.name for p in (ROOT / 'drivers').glob('*.h')): header('drivers/' + h)
out.append('// ---- in place of device_prefs.cpp\nnamespace device_prefs { bool G435ReadDuringAudio() { return false; } }\n')
source('hid.cpp')
for s in sorted(p.name for p in (ROOT / 'drivers').glob('*.cpp')):
    if 'drivers/' + s not in SKIP: source('drivers/' + s)

# The order the drivers run in, from devices.cpp: the first one that knows a device keeps it for itself.
text = read('devices.cpp')
order = text[text.index('    PollSinowealthReceiver(ctx);'):text.index('    TagBluetoothControllers(ctx);')].rstrip()
out.append('// ---- devices.cpp: the order they run in\nvoid PollDrivers(PollContext& ctx) {\n' + order + '\n}\n')

# windows.devices.power.h names BatteryStatus without its namespace, and has one interface twice (see xinput.cpp).
last = ['windows.system.power.h', 'windows.devices.power.h', 'windows.gaming.input.h']
system.sort(key=lambda h: h == 'hidclass.h')   # after batclass.h, which would define the same GUID again
code = [f'#include <{h}>' for h in system if h not in last]
code += ['#ifndef ____FIReference_1_boolean_INTERFACE_DEFINED__', '#define ____FIReference_1_boolean_INTERFACE_DEFINED__', '#endif',
         f'#include <{last[0]}>', *globals_, *[f'#include <{h}>' for h in last[1:]],
         '', 'namespace { namespace PebbleBatteries { namespace bh {', '\n'.join(out) + '} } }  // namespace bh', '']
commit = subprocess.run(['git', '-C', sys.argv[1], 'log', '-1', '--format=%H, %cs'], capture_output=True, text=True, check=True).stdout.strip()
mod = MOD.read_text(encoding='utf-8')
if mod.count(FROM) != 1 or mod.count(TO) != 1: raise SystemExit(f'{MOD} does not have the two marks once each')
a, z = mod.index(FROM), mod.index(TO)
MOD.write_text(mod[:a] + f'{FROM} ({commit})\n' + '\n'.join(code) + mod[z:], encoding='utf-8', newline='\n')
print(f'{sum(o.count("// ---- ") for o in out)} files, {sum(map(len, code)) // 1024} KB, {commit}')
