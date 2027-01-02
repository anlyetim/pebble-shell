# Builds PebbleShell.exe from the Windhawk mod's source, which is only read.
#   powershell -ExecutionPolicy Bypass -File build.ps1 [-Source <pebble-shell.wh.cpp>] [-Arch x86|x64] [-Test]
# 32-bit by default: measured on the same steps it needs about half the memory of the 64-bit build.
# Needs Windhawk's compiler (or any folder with the same clang, given with -Compiler).
param(
    [string]$Source = "$PSScriptRoot\..\pebble-shell.wh.cpp",
    [string]$Compiler = "$env:ProgramFiles\Windhawk\Compiler",
    [ValidateSet('x64', 'x86')][string]$Arch = 'x86',
    [switch]$Test,
    [string]$As   # trials only: the same code under another version, in a folder of its own, to have something to update to
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$utf8 = New-Object Text.UTF8Encoding($false, $true)   # strict: broken text stops the build
function Read-Text($path) { [IO.File]::ReadAllText($path, $utf8).Replace("`r`n", "`n").TrimStart([char]0xFEFF) }
function Write-Text($path, $text) { [IO.File]::WriteAllText($path, $text, (New-Object Text.UTF8Encoding($false))) }

$name = 'PebbleShell' + $(if ($Test) { 'Test' }) + $(if ($Arch -eq 'x64') { '64' })
$gen = Join-Path $root "build\$name"
$out = Join-Path $root 'out'
if ($As) {
    $gen += "-as-$As"; $out += "\as-$As"
}
[void](New-Item -ItemType Directory -Force $gen, $out)
$code = Read-Text $Source
# The exact version, "v1.0.1", stands once in the mod's source. Everything that shows a version here gets it from there.
$release = [regex]::Matches($code, '(?m)^\s*constexpr wchar_t kRelease\[\] = L"([^"\n]*)";')
if ($release.Count -ne 1) { throw "The source must have one line like: constexpr wchar_t kRelease[] = L`"v1.0.1`";   ($($release.Count) found in $Source)" }
$version = $release[0].Groups[1].Value
if ($As) { $code = $code.Replace("kRelease[] = L`"$version`"", "kRelease[] = L`"$As`""); $version = $As }
if ($version -notmatch '^v(\d+)\.(\d+)(?:\.(\d+))?(?:r(\d+))?$' -or !($Matches[3] -or $Matches[4])) { throw "kRelease in the source is '$version'; it must look like v1.0.1 or v1.0.1r1 (before: v1.0r57)" }
# Windows' own four numbers, in the same order as the releases: v1.0r58 is 1.0.0.58, v1.0.1 is 1.0.1.0, v1.0.1r1 is 1.0.1.1
$v = [int]$Matches[1], [int]$Matches[2], [int]('0' + $Matches[3]), [int]('0' + $Matches[4])
if ($code -notmatch '(?m)^// @compilerOptions\s+(.+)$') { throw 'The source has no @compilerOptions' }
$options = $Matches[1].Trim().Replace('-Wl,--export-all-symbols,', '-Wl,') -split '\s+'

# ---- the mod's settings and their defaults: name[index].field = value
function Get-Defaults($code) {
    $m = [regex]::Match($code, '(?s)// ==WindhawkModSettings==\s*/\*\n(.*?)\*/')
    if (!$m.Success) { throw 'The source has no settings' }
    $list = New-Object Collections.Generic.List[object]
    $stack = New-Object Collections.Generic.List[object]   # col, path, index
    $skip = -1
    foreach ($line in $m.Groups[1].Value.Split("`n")) {
        if ($line -notmatch '^( *)((?:- )*)(.*?)\s*$' -or !$Matches[3]) { continue }
        $lead = $Matches[1].Length; $dashes = $Matches[2].Length / 2; $rest = $Matches[3]
        if ($skip -ge 0) { if ($dashes -and $lead -ge $skip) { continue }; $skip = -1 }
        $col = $lead + 2 * $dashes
        $scalar = $rest -notmatch '^(\$?[A-Za-z_][\w:-]*):(?:\s+(.*))?$'
        if (!$scalar) { $key = $Matches[1]; $value = $Matches[2] } else { $value = $rest }
        if (!$scalar -and $key[0] -eq '$') { if (!$value) { $skip = $col }; continue }
        while ($stack.Count -and $stack[$stack.Count - 1].col -ge $col) { $stack.RemoveAt($stack.Count - 1) }
        $path = ''
        if ($stack.Count) {
            $top = $stack[$stack.Count - 1]
            if ($dashes -eq 2 -or $scalar) { $top.index++ }
            $path = $top.path + $(if ($top.index -ge 0) { "[$($top.index)]" })
        }
        if (!$scalar) { $path = $(if ($path) { "$path." }) + $key }
        if (!$scalar -and !$value) { $stack.Add([pscustomobject]@{ col = $col; path = $path; index = -1 }); continue }
        if ($value -match '^"(.*)"$') { $value = $Matches[1].Replace('\"', '"').Replace('\\', '\') }
        elseif ($value -match "^'(.*)'$") { $value = $Matches[1].Replace("''", "'") }
        $list.Add([pscustomobject]@{ name = $path; value = $value })
    }
    , $list
}
$defaults = Get-Defaults $code
if ($defaults.Count -lt 100) { throw "Only $($defaults.Count) settings were read" }
# The settings the app adds: Windows' own do not disturb along with the shell's, looking for updates, reaching Task Manager.
foreach ($add in @(('windowsDnd', 'true'), ('updateCheck', 'true'), ('appThemeTaskmgr', 'false'))) {
    if ($defaults.name -contains $add[0]) { throw "The mod now has a setting $($add[0]) of its own" }
    $defaults.Add([pscustomobject]@{ name = $add[0]; value = $add[1] })
}
$quote = { param($s) 'L"' + $s.Replace('\', '\\').Replace('"', '\"') + '"' }
Write-Text "$gen\defaults.inc" (($defaults | ForEach-Object { "{$(& $quote $_.name), $(& $quote $_.value)}," }) -join "`n")

# ---- which programs are left alone (the mod's @exclude lines, plus the app's own and Windhawk)
$exclude = @('*\PebbleShell*', 'PebbleShell*.exe')
foreach ($line in [regex]::Matches($code, '(?m)^// @exclude\s+(\S.*?)\s*$')) { $exclude += $line.Groups[1].Value }
Write-Text "$gen\exclude.inc" (($exclude | Sort-Object -Unique | ForEach-Object { 'LR"(' + $_ + ')",' }) -join "`n")

# ---- symbols with no export: one entry per Explorer file named in the source's symbol hooks
$symBlock = [regex]::Match($code, '(?s)#ifdef _WIN64.*?\n#endif').Value
$symByFile = [ordered]@{}
foreach ($fn in [regex]::Matches($symBlock, '(?s)//\s*(\S+\.dll)\s*\n\s*WindhawkUtils::SYMBOL_HOOK hooks\[\]\s*=\s*\{(.*?)\n    \};')) {
    $file = $fn.Groups[1].Value
    $names = foreach ($m in [regex]::Matches($fn.Groups[2].Value, 'LR"\((.*?)\)"')) { $m.Groups[1].Value }
    if (-not $symByFile.Contains($file)) { $symByFile[$file] = New-Object Collections.Generic.List[string] }
    foreach ($n in $names) { if (-not $symByFile[$file].Contains($n)) { $symByFile[$file].Add($n) } }
}
if ($symByFile.Count -eq 0) { throw 'No symbol hooks found in the source' }
$symInc = foreach ($file in $symByFile.Keys) {
    '{ L"' + $file + '", { ' + (($symByFile[$file] | ForEach-Object { '"' + $_.Replace('\', '\\').Replace('"', '\"') + '"' }) -join ', ') + ' } },'
}
Write-Text "$gen\symbols.inc" ($symInc -join "`n")

# ---- the small changes
$texts = (Read-Text "$root\src\texts.txt").Trim("`n")
foreach ($row in $texts.Split("`n")) { if ($row.Split('|').Count -ne 12) { throw "Not in 12 languages: $row" } }
$parts = [regex]::Matches((Read-Text "$root\src\patches.txt"),
    '(?ms)^@@@ (?<name>[^\n]+)\n@@@ find\n(?<find>.*?)\n(?:@@@ before\n(?<before>.*?)\n)?@@@ replace\n(?<new>.*?)\n@@@ end$')
$spots = @()
foreach ($p in $parts) {
    $find = $p.Groups['find'].Value; $new = $p.Groups['new'].Value.Replace('@@TEXTS@@', $texts)
    $at = $code.IndexOf($find, [StringComparison]::Ordinal)
    if ($p.Groups['before'].Success) {   # one of several: the last one in front of this text
        $mark = $code.IndexOf($p.Groups['before'].Value, [StringComparison]::Ordinal)
        $at = if ($mark -lt 0) { -1 } else { $code.LastIndexOf($find, $mark, [StringComparison]::Ordinal) }
    } elseif ($at -ge 0 -and $code.IndexOf($find, $at + 1, [StringComparison]::Ordinal) -ge 0) {
        throw "Change '$($p.Groups['name'].Value)': its text is there more than once"
    }
    if ($at -lt 0) { throw "Change '$($p.Groups['name'].Value)': its text is no longer in the mod. Look at src\patches.txt" }
    $code = $code.Substring(0, $at) + $new + $code.Substring($at + $find.Length)
}
$cpp = "$gen\pebble-shell-app.cpp"
Write-Text $cpp ($code + "`n#include `"app.cpp`"`n")
$hostName = "" -replace "Test","TestHost" -replace "^PebbleShell$","PebbleShellHost"
if ($name -eq "PebbleShell") { $hostName = "PebbleShellHost" } elseif ($Test) { $hostName = "PebbleShellTestHost" }
$helperName = if ($Test) { "PebbleShellTestHelper" } else { "PebbleShellHelper" }
$hostCpp = "$gen\pebble-shell-host.cpp"
Write-Text $hostCpp ($code + "`n#include `"host/host.cpp`"`n")

# ---- icon, version and manifest, as a compiled resource file
Add-Type -AssemblyName System.Drawing
function New-Picture([int]$n) {
    $b = New-Object Drawing.Bitmap $n, $n
    $g = [Drawing.Graphics]::FromImage($b)
    $g.SmoothingMode = 'AntiAlias'; $g.PixelOffsetMode = 'Half'
    $k = $n / 360
    $g.TranslateTransform($n / 2, $n / 2); $g.ScaleTransform($k, $k); $g.TranslateTransform(-256, -258)
    $xy = 96,278,96,202,108,134,134,124,156,116,184,152,200,176,234,166,278,166,312,176,328,152,356,116,378,124,404,134,416,202,416,278,416,352,348,394,256,394,164,394,96,352,96,278
    $pts = for ($i = 0; $i -lt $xy.Count; $i += 2) { New-Object Drawing.PointF $xy[$i], $xy[$i + 1] }
    $path = New-Object Drawing.Drawing2D.GraphicsPath
    $path.AddBeziers([Drawing.PointF[]]$pts); $path.CloseFigure()
    $lilac = [Drawing.Color]::FromArgb(0xD4, 0xB6, 0xF7)
    $pen = New-Object Drawing.Pen $lilac, 32.2
    $pen.LineJoin = 'Round'
    $g.DrawPath($pen, $path)
    $brush = New-Object Drawing.SolidBrush $lilac
    foreach ($x in 198, 314) { $g.FillEllipse($brush, [float]($x - 21.85), [float](284 - 21.85), [float]43.7, [float]43.7) }
    $g.Dispose()
    $s = New-Object IO.MemoryStream
    $b.Save($s, [Drawing.Imaging.ImageFormat]::Png); $b.Dispose()
    , $s.ToArray()
}
$res = New-Object IO.MemoryStream
$w = New-Object IO.BinaryWriter $res
function Add-Resource([int]$type, [int]$id, [byte[]]$data, [int]$lang = 1033) {
    $w.Write([int]$data.Length); $w.Write([int]32)
    $w.Write([uint16]0xFFFF); $w.Write([uint16]$type); $w.Write([uint16]0xFFFF); $w.Write([uint16]$id)
    $w.Write([int]0); $w.Write([uint16]0x1030); $w.Write([uint16]$lang); $w.Write([int]0); $w.Write([int]0)
    $w.Write($data)
    while ($res.Length % 4) { $w.Write([byte]0) }
}
$w.Write([int]0); $w.Write([int]32); $w.Write([uint32]0x0000FFFF); $w.Write([uint32]0x0000FFFF); $w.Write((New-Object byte[] 16))
$group = New-Object IO.MemoryStream
$gw = New-Object IO.BinaryWriter $group
$sizes = 16, 24, 32, 48, 64, 128, 256
$gw.Write([uint16]0); $gw.Write([uint16]1); $gw.Write([uint16]$sizes.Count)
$id = 1
foreach ($n in $sizes) {
    $png = New-Picture $n
    Add-Resource 3 $id $png
    $gw.Write([byte]($n % 256)); $gw.Write([byte]($n % 256)); $gw.Write([uint16]0); $gw.Write([uint16]1); $gw.Write([uint16]32)
    $gw.Write([int]$png.Length); $gw.Write([uint16]$id)
    $id++
}
Add-Resource 14 1 $group.ToArray()
function New-Block([string]$key, [byte[]]$value, [int]$valueLength, [int]$text, [byte[][]]$children) {
    $s = New-Object IO.MemoryStream; $b = New-Object IO.BinaryWriter $s
    $b.Write([uint16]0); $b.Write([uint16]$valueLength); $b.Write([uint16]$text)
    $b.Write([Text.Encoding]::Unicode.GetBytes($key + "`0"))
    while ($s.Length % 4) { $b.Write([byte]0) }
    if ($value) { $b.Write($value) }
    foreach ($c in $children) { if ($c) { while ($s.Length % 4) { $b.Write([byte]0) }; $b.Write($c) } }
    $s.Position = 0; $b.Write([uint16]$s.Length)
    , $s.ToArray()
}
$fixed = New-Object IO.MemoryStream; $fw = New-Object IO.BinaryWriter $fixed
foreach ($n in 0xFEEF04BDL, 0x10000, ($v[0] * 65536 + $v[1]), ($v[2] * 65536 + $v[3]), ($v[0] * 65536 + $v[1]), ($v[2] * 65536 + $v[3]), 0x3F, 0, 0x40004, 1, 0, 0, 0) { $fw.Write([uint32]$n) }
# What Windows shows under Properties > Details.
function Add-Version([string]$what, [string]$file) {
    $strings = foreach ($pair in @(('CompanyName', 'moksha'), ('FileDescription', $what), ('FileVersion', $version), ('InternalName', ($file -replace '\.\w+$')),
            ('LegalCopyright', 'GPL-3.0, moksha'), ('OriginalFilename', $file), ('ProductName', 'Pebble Shell'), ('ProductVersion', $version))) {
        , (New-Block $pair[0] ([Text.Encoding]::Unicode.GetBytes($pair[1] + "`0")) ($pair[1].Length + 1) 1 @())
    }
    $table = New-Block '040904B0' $null 0 1 $strings
    $info = New-Block 'StringFileInfo' $null 0 1 @(, $table)
    $tr = New-Block 'Translation' ([byte[]](0x09, 0x04, 0xB0, 0x04)) 4 0 @()
    $var = New-Block 'VarFileInfo' $null 0 1 @(, $tr)
    Add-Resource 16 1 (New-Block 'VS_VERSION_INFO' $fixed.ToArray() 52 0 @($info, $var))
}
function Start-Resources {
    $script:res = New-Object IO.MemoryStream
    $script:w = New-Object IO.BinaryWriter $res
    $w.Write([int]0); $w.Write([int]32); $w.Write([uint32]0x0000FFFF); $w.Write([uint32]0x0000FFFF); $w.Write((New-Object byte[] 16))
}
Add-Version 'Pebble Shell' 'PebbleShell.exe'
Add-Resource 24 1 ([IO.File]::ReadAllBytes("$root\src\app.manifest"))
[IO.File]::WriteAllBytes("$gen\app.res", $res.ToArray())
foreach ($bits in '64', '32', 'Arm64') {
    $kind = $(if ($bits -eq 'Arm64') { 'ARM64' } else { "$bits-bit" })
    Start-Resources
    Add-Version "Pebble Shell helper ($kind)" "PebbleShellHelper$bits.exe"
    [IO.File]::WriteAllBytes("$gen\helper$bits.res", $res.ToArray())
    Start-Resources
    Add-Version "Pebble Shell library ($kind)" "PebbleShellHost$bits.dll"
    [IO.File]::WriteAllBytes("$gen\host$bits.res", $res.ToArray())
}

# ---- compile
$target = if ($Arch -eq 'x64') { 'x86_64' } else { 'i686' }
$clang = "$Compiler\bin\clang++.exe"
$common = @('-std=c++23', '-Os', '-s', '-municode', '-static', '-ffunction-sections', '-fdata-sections',
    "-DAPP_VERSION=L`"$version`"", '-DWH_MOD_ID=L"pebble-shell"', "-DWH_MOD_VERSION=L`"$version`"",
    '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00', '-DNTDDI_VERSION=0x0A000008', '-DUNICODE', '-D_UNICODE',
    '-Wno-pragma-pack', '-Wno-logical-op-parentheses', '-Wno-macro-redefined', '-Wno-deprecated-declarations')
# Paths of this computer stay out of the files (__FILE__ is kept in them by C++/WinRT's error reports).
$common += "-ffile-prefix-map=$root=."
if ($Test) { $common += '-DPEBBLE_TEST' }

# Builds one target. $tgt: x86_64, i686 or aarch64. Returns the output path.
function Build-One($label, $tgt, [string[]]$extra, [string[]]$sources, [string[]]$libs, $output) {
    $dir = Join-Path $gen $label
    [void](New-Item -ItemType Directory -Force $dir)
    $args = @("--target=$tgt-w64-mingw32") + $common + $extra + $sources + @('-Wl,--gc-sections', "-Wl,-Map=$dir\map.txt", '-o', $output) + $libs
    Write-Text "$dir\args.rsp" (($args | ForEach-Object { '"' + $_.Replace('\', '\\').Replace('"', '\"') + '"' }) -join "`n")
    if (Test-Path $output) { Remove-Item $output }
    $run = Start-Process $clang "@`"$dir\args.rsp`"" -NoNewWindow -Wait -PassThru -RedirectStandardError "$dir\compiler.log"
    if ($run.ExitCode -or !(Test-Path $output)) {
        "=== $label ($tgt) failed:"
        Select-String -Path "$dir\compiler.log" -Pattern 'error' -Context 0, 4 | Select-Object -First 25 | ForEach-Object { $_.ToString() }
        throw "The compiler failed; everything it said is in $dir\compiler.log"
    }
    $output
}

$clock = [Diagnostics.Stopwatch]::StartNew()
$inc = @('-I', "$root\src\shim", '-I', "$root\src", '-I', $gen, '-include', 'app_api.h')
$minhook = @('-I', "$root\third_party\minhook\include") + (Get-ChildItem "$root\third_party\minhook\src" -Recurse -Include *.c | ForEach-Object { $_.FullName })
$other = if ($Arch -eq 'x64') { 'i686' } else { 'x86_64' }

# The shell exe.
$exe = "$out\$name.exe"
Build-One 'app' $target (@('-mwindows', '-DPEBBLE_APP') + $inc) @($cpp, "$gen\app.res") (@($options) + '-lole32 -lwinhttp -lbcrypt -Wl,--delayload=winhttp.dll -lunwind -lkernel32'.Split()) $exe | Out-Null

# The library that dresses other programs, one for each kind of program, and a helper exe of the same kind to reach them.
$hostLibs = ($options + '-lole32 -lunwind -lkernel32 -lshlwapi -luser32 -ldbghelp'.Split())
foreach ($a in @('x86_64', 'i686', 'aarch64')) {
    $bits = @{ x86_64 = '64'; i686 = '32'; aarch64 = 'Arm64' }[$a]
    $engine = $(if ($a -eq 'aarch64') { @() } else { $minhook })   # MinHook knows no ARM64, see src\host\hook_arm64.h
    Build-One "host$bits" $a (@('-shared', '-DPEBBLE_HOST_DLL', '-DPEBBLE_APP') + $inc + $engine) @("$gen\pebble-shell-host.cpp", "$gen\host$bits.res") $hostLibs "$out\$($hostName)$bits.dll" | Out-Null
    Build-One "helper$bits" $a @('-mwindows', '-DPEBBLE_APP', '-I', "$root\src\theme", '-I', $gen) @("$root\src\theme\helper.cpp", "$gen\helper$bits.res") '-lshlwapi -luser32 -ldbghelp -lwinhttp -lole32'.Split() "$out\$($helperName)$bits.exe" | Out-Null
}

# The setup, carrying the files above. Its window is the one of the mod's installer.
$setupName = "${name}AppSetup.exe"
if ($Arch -eq 'x86') {
    Start-Resources
    $ico = [IO.File]::ReadAllBytes("$root\src\setup\setup.ico")
    $count = [BitConverter]::ToUInt16($ico, 4)
    $group = New-Object IO.MemoryStream
    $group.Write($ico, 0, 6)
    for ($i = 0; $i -lt $count; $i++) {
        $e = 6 + 16 * $i
        $size = [BitConverter]::ToInt32($ico, $e + 8); $off = [BitConverter]::ToInt32($ico, $e + 12)
        Add-Resource 3 ($i + 1) ([byte[]]$ico[$off..($off + $size - 1)])
        $group.Write($ico, $e, 12); $group.Write([BitConverter]::GetBytes([uint16]($i + 1)), 0, 2)
    }
    Add-Resource 14 1 $group.ToArray()
    Add-Version 'Pebble Shell Setup' 'PebbleShellAppSetup.exe'
    Add-Resource 24 1 ([IO.File]::ReadAllBytes("$root\src\setup\setup.manifest"))
    $carried = 'PebbleShell.exe', 'PebbleShellHelper64.exe', 'PebbleShellHelper32.exe', 'PebbleShellHost64.dll', 'PebbleShellHost32.dll', 'PebbleShellHelperArm64.exe', 'PebbleShellHostArm64.dll' | ForEach-Object { $_ -replace '^PebbleShell', $name }  # as kFiles in package.h
    for ($i = 0; $i -lt $carried.Count; $i++) { Add-Resource 10 (101 + $i) ([IO.File]::ReadAllBytes("$out\$($carried[$i])")) }
    [IO.File]::WriteAllBytes("$gen\setup.res", $res.ToArray())
    Build-One 'setup' 'x86_64' @('-mwindows', "-DSETUP_VERSION=L`"$version`"", '-I', "$root\src\setup") @("$root\src\setup\setup.cpp", "$gen\setup.res") `
        '-lcomctl32 -lshell32 -lole32 -luuid -ladvapi32 -luser32 -lgdi32 -ld2d1 -ldwrite -ldwmapi -lwinhttp -lbcrypt -lversion -lunwind -lkernel32'.Split() "$out\$setupName" | Out-Null
    if (!$Test) { Write-Text "$out\PebbleShellAppSetup.exe.sha256" ((Get-FileHash "$out\PebbleShellAppSetup.exe" -Algorithm SHA256).Hash.ToLower() + "  PebbleShellAppSetup.exe`n") }
}

$files = Get-ChildItem $out -Filter "$name*.exe"
$hash = (Get-FileHash $exe -Algorithm SHA256).Hash.ToLower()
if (!$Test) { Write-Text "$exe.sha256" (($out | Get-ChildItem -Filter 'PebbleShell*' -File | Where-Object { $_.Name -notmatch 'Test|Idle|\.sha256$' } | ForEach-Object { (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower() + '  ' + $_.Name }) -join "`n") }
Get-ChildItem $out -Filter "$($name)*" -File | Where-Object { $_.Extension -in '.exe', '.dll' } | ForEach-Object { '{0,-26} {1,7:N0} KB' -f $_.Name, ($_.Length / 1KB) }
"version $version  ·  $($defaults.Count) settings  ·  $([int]$clock.Elapsed.TotalSeconds) s"
"SHA-256 $hash"
