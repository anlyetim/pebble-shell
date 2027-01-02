# Windhawk 2.0 and ARM computers, in trial mode with made-up Windhawk folders. No administrator.
# The made-up folders use the real Windhawk's compiler and engine libraries (only read): Windhawk 1.7.3
# already has the arm64 libraries and the aarch64 compiler, so the ARM trials really compile for arm64.
# Not tried here: a real ARM computer, a real Windhawk 2.0.
#   .\windhawk2-tests.ps1 [-Only x64|arm|tools|window]   one part. Parts that install wait for each other (one setup at a time, 5 s), so run them one after another.
param([string]$Only)
$ErrorActionPreference='Stop'
$exe=(Resolve-Path "$PSScriptRoot\..\dist\PebbleShellWindhawkInstaller.exe").Path
$tag=if($Only){$Only}else{'all'}
$root="$env:TEMP\PebbleShellSetupW2-$tag";$data="$root\Windhawk";$reg="w2$tag"
$keyName="Software\PebbleShellSetupTest\$reg";$key="HKCU:\$keyName";$mods="$key\Engine\Mods"
$real="$env:ProgramFiles\Windhawk";$engine=(Get-ChildItem "$real\Engine" -Directory|Where-Object{Test-Path "$($_.FullName)\arm64\windhawk.lib"}|Select-Object -First 1).FullName
$pass=0;$fail=0
function Ok($what,$cond){if($cond){$script:pass++;"  ok    $what"}else{$script:fail++;"  FAIL  $what"}}

# A made-up Windhawk folder: windhawk.ini (with or without the development tools) and, for 2.0, ModsRuntime.
$wh="$root\Program";$ini="$wh\windhawk.ini"
function Folder([switch]$NoTools,[switch]$Runtime){
 New-Item "$wh" -ItemType Directory -Force|Out-Null
 Set-Content "$wh\windhawk.exe" 'stand-in, never started'
 $l=@('[Storage]','Portable=0',"EnginePath=$engine",'AppDataPath=%ProgramData%\Windhawk','RegistryKey=HKLM\SOFTWARE\Windhawk')
 if(!$NoTools){$l+=@("CompilerPath=$real\Compiler","UIPath=UI")}
 [IO.File]::WriteAllText($ini,($l -join "`r`n")+"`r`n",[Text.Encoding]::Unicode)
 Remove-Item "$wh\ModsRuntime" -Recurse -Force -ErrorAction SilentlyContinue
 if($Runtime){foreach($b in '32','64','arm64'){New-Item "$wh\ModsRuntime\$b" -ItemType Directory -Force|Out-Null
  foreach($n in 'libc++.whl','libunwind.whl','windhawk-mod-shim.dll'){Set-Content "$wh\ModsRuntime\$b\$n" "from ModsRuntime $b $n"}}}
}
function Reset{
 if(Test-Path $key){Remove-Item $key -Recurse}
 Remove-Item $data -Recurse -Force -ErrorAction SilentlyContinue
 Remove-Item "$root\Setup" -Recurse -Force -ErrorAction SilentlyContinue
 New-Item "$data\ModsSource",$mods -ItemType Directory -Force|Out-Null
}
function Snap{
 $o=New-Object Collections.Generic.List[string]
 foreach($k in @(Get-Item $key)+@(Get-ChildItem $key -Recurse)){$o.Add("K $($k.Name)");foreach($n in ($k.GetValueNames()|Sort-Object)){$o.Add("V $($k.Name) $n $($k.GetValue($n))")}}
 foreach($f in Get-ChildItem $data -Recurse -File){$o.Add("F $($f.FullName) $((Get-FileHash -LiteralPath $f.FullName).Hash)")}
 ($o|Sort-Object) -join "`n"
}
function Run{$script:out=(& $exe "--test-root=$root" "--test-reg=$reg" --lang=en "--test-ini=$ini" "--test-source=$src" @args|Out-String);$script:code=$LASTEXITCODE}
function Log{Get-Content "$root\Setup\setup.log" -Raw -Encoding UTF8}
function Lib{(Get-ItemProperty "$mods\pebble-shell").LibraryFileName}
function Machine($f){$b=[IO.File]::ReadAllBytes($f);$pe=[BitConverter]::ToInt32($b,0x3c);'{0:X4}' -f [BitConverter]::ToUInt16($b,$pe+4)}
# The stand-in writes the WH_WINDHAWK_VERSION it was compiled with into the DLL as text.
$srcDir="$env:TEMP\PebbleShellSetupW2Src-$tag";New-Item $srcDir -ItemType Directory -Force|Out-Null;$src="$srcDir\mod.cpp"
[IO.File]::WriteAllText($src,(@('// ==WindhawkMod==','// @id              pebble-shell','// @name            Stand-in','// @version         1.0','// @include         a.exe','// ==/WindhawkMod==',
 '// ==WindhawkModSettings==','/*','- on: true','*/','// ==/WindhawkModSettings==','#include <windows.h>',"constexpr wchar_t kRelease[] = L`"$((Get-Item $exe).VersionInfo.ProductVersion)`";",
 '#define TEXT2(x) #x','#define TEXT1(x) TEXT2(x)','#ifdef WH_WINDHAWK_VERSION','extern "C" __declspec(dllexport) const char kSeen[] = "WHV=" TEXT1(WH_WINDHAWK_VERSION);','#endif','BOOL Wh_ModInit(){return TRUE;}') -join "`n"),(New-Object Text.UTF8Encoding $false))
function Seen($f,$v){[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($f)).Contains("WHV=$v")}

try{
if(!$engine){throw 'no Windhawk engine folder with arm64 libraries'}

if(!$Only -or $Only -eq 'x64'){
'Windhawk 2.0, 64-bit Intel/AMD computer'
Folder -Runtime;Reset
Run --dry-run --install --test-windhawk-version=2.0.0
Ok 'dry run: 32 and 64 bit, version 0x02000000, -restart-bg' ($code -eq 0 -and $out -match 'Compile for 32, 64 in' -and $out -match 'Windhawk 2\.0\.0 \(WH_WINDHAWK_VERSION=0x02000000\)' -and $out -match '\(windhawk\.exe -restart-bg\)')
Run --install --test-windhawk-version=2.0.0;$log=Log
Ok 'installed' ($code -eq 0 -and (Lib) -match '^pebble-shell_1\.0_\d{6}\.dll$')
Ok 'DLLs: 32 and 64 bit, no arm64' ((Machine "$data\Engine\Mods\32\$(Lib)") -eq '014C' -and (Machine "$data\Engine\Mods\64\$(Lib)") -eq '8664' -and !(Test-Path "$data\Engine\Mods\arm64"))
Ok 'the 64-bit DLL was built with WH_WINDHAWK_VERSION=0x02000000' (Seen "$data\Engine\Mods\64\$(Lib)" '0x02000000')
Ok 'runtime libraries from ModsRuntime, as Windhawk 2 keeps them' ((Get-Content "$data\Engine\Mods\64\libc++.whl") -eq 'from ModsRuntime 64 libc++.whl' -and (Get-Content "$data\Engine\Mods\32\windhawk-mod-shim.dll") -eq 'from ModsRuntime 32 windhawk-mod-shim.dll')
Ok 'registry: include, version, on, one setting' ((Get-ItemProperty "$mods\pebble-shell").Include -eq 'a.exe' -and (Get-ItemProperty "$mods\pebble-shell").Version -eq '1.0' -and (Get-ItemProperty "$mods\pebble-shell").Disabled -eq 0 -and (Get-ItemProperty "$mods\pebble-shell\Settings").on -eq 1)
Ok 'log: compile times' ($log -match '32 bit: compiler returned 0, \d+ bytes, \d+ s' -and $log -match '64 bit: compiler returned 0')
'Windhawk 1.x updated to 2.0: the same release is compiled again'
Folder -Runtime;Reset
Run --install --test-windhawk-version=1.7.3
Run --dry-run --install --test-windhawk-version=1.7.3
Ok 'with 1.7.3: installed already' ($out -match 'installed already, install again over')
(Get-Item "$wh\windhawk.exe").LastWriteTime=(Get-Date).AddMinutes(5)  # Windhawk 2 installed after the files were compiled
Run --dry-run --install --test-windhawk-version=2.0.0
Ok 'with 2.0: an update, compiled before this Windhawk' ($code -eq 0 -and $out -match ': update from ' -and $out -match 'compiled before this Windhawk: compile again')
Run --install --test-windhawk-version=2.0.0
(Get-Item "$wh\windhawk.exe").LastWriteTime=(Get-Date).AddMinutes(-5)
Run --dry-run --install --test-windhawk-version=2.0.0
Ok 'compiled again: installed already' ($out -match 'installed already, install again over' -and $out -notmatch 'compile again')
'A compiler that runs out of memory'
Folder -Runtime;Reset
Run --install --test-windhawk-version=2.0.0 --fail-at=oom-once;$log=Log
Ok 'once: compiled again alone, installed' ($code -eq 0 -and $log -match '32: out of memory, compiling it once more, alone' -and (Lib))
Reset;$before=Snap
Run --install --test-windhawk-version=2.0.0 --fail-at=oom
Ok 'twice: says there was not enough memory, nothing changed' ($code -eq 1 -and $out -match 'not enough free memory' -and (Snap) -eq $before)
'Windhawk 1.7.3: the same as before'
Folder;Reset
Run --dry-run --install --test-windhawk-version=1.7.3
Ok 'dry run: 32 and 64 bit, 0x01070300, -restart -tray-only' ($code -eq 0 -and $out -match 'Compile for 32, 64 in' -and $out -match 'WH_WINDHAWK_VERSION=0x01070300' -and $out -match '\(windhawk\.exe -restart -tray-only\)')
'Versions it does not know'
Run --dry-run --install --test-windhawk-version=3.0.0
Ok 'Windhawk 3.0 stops with a clear text' ($code -eq 1 -and $out -match 'made for Windhawk 1\.x and 2\.x\. The installed version is 3\.0\.0')
Run --dry-run --install --test-windhawk-version=0.9.0
Ok 'Windhawk 0.9 stops too' ($code -eq 1 -and $out -match 'installed version is 0\.9\.0')
Run --dry-run --install --test-windhawk-version=2.0.0 --test-arch=x86
Ok '32-bit Windows stops' ($code -eq 1 -and $out -match '64-bit Windows on Intel, AMD and ARM')
}

if(!$Only -or $Only -eq 'arm'){
foreach($v in '1.7.3','2.0.0'){
"ARM computer, Windhawk $v"
if($v -eq '2.0.0'){Folder -Runtime}else{Folder};Reset
$hex=if($v -eq '2.0.0'){'0x02000000'}else{'0x01070300'}
Run --dry-run --install "--test-windhawk-version=$v" --test-arch=arm64
Ok 'dry run: 32, 64 and arm64' ($code -eq 0 -and $out -match 'Compile for 32, 64, arm64 in' -and $out -match "WH_WINDHAWK_VERSION=$hex" -and $out -match 'Engine\\Mods\\ 32, 64, arm64')
Run --install "--test-windhawk-version=$v" --test-arch=arm64;$log=Log;$l=Lib
Ok 'installed' ($code -eq 0 -and $l)
Ok 'DLLs: 32 bit x86, 64 bit x64, arm64 ARM64, all with the version' ((Seen "$data\Engine\Mods\arm64\$l" $hex) -and (Seen "$data\Engine\Mods\32\$l" $hex) -and (Machine "$data\Engine\Mods\32\$l") -eq '014C' -and (Machine "$data\Engine\Mods\64\$l") -eq '8664' -and (Machine "$data\Engine\Mods\arm64\$l") -eq 'AA64')
Ok 'log: three compilers' ($log -match 'arm64: compiler returned 0, \d+ bytes')
$want=if($v -eq '2.0.0'){'from ModsRuntime arm64 libc++.whl'}else{$null}
if($want){Ok 'arm64 runtime libraries from ModsRuntime' ((Get-Content "$data\Engine\Mods\arm64\libc++.whl") -eq $want)}
else{Ok 'arm64 runtime libraries from the compiler' ((Get-FileHash "$data\Engine\Mods\arm64\libc++.whl").Hash -eq (Get-FileHash "$real\Compiler\aarch64-w64-mingw32\bin\libc++.dll").Hash -and (Test-Path "$data\Engine\Mods\arm64\windhawk-mod-shim.dll"))}
$ready="$srcDir\ready-$v";New-Item $ready -ItemType Directory -Force|Out-Null
foreach($b in '32','64','arm64'){Copy-Item "$data\Engine\Mods\$b\$l" "$ready\$b.dll" -Force}
# Update, with a failure after the arm64 file: everything goes back.
$before=Snap
Run --install "--test-windhawk-version=$v" --test-arch=arm64 "--test-dlls=$ready" --fail-at=dllarm64
Ok 'failure after the arm64 file: put back as it was' ($code -eq 1 -and $out -match 'put back as it was' -and (Snap) -eq $before)
Run --install "--test-windhawk-version=$v" --test-arch=arm64 "--test-dlls=$ready"
Ok 'update: a new file in all three, the one in use before is kept until the next update' ($code -eq 0 -and (Lib) -ne $l -and @('32','64','arm64'|Where-Object{(Test-Path "$data\Engine\Mods\$_\$(Lib)") -and (Test-Path "$data\Engine\Mods\$_\$l")}).Count -eq 3)
Run --install "--test-windhawk-version=$v" --test-arch=arm64 "--test-dlls=$ready"
Ok 'next update: the file from two updates ago is gone from all three' ($code -eq 0 -and @('32','64','arm64'|Where-Object{Test-Path "$data\Engine\Mods\$_\$l"}).Count -eq 0)
Run --remove "--test-windhawk-version=$v" --test-arch=arm64
Ok 'removed, no Pebble Shell DLL left in 32, 64 or arm64' ($code -eq 0 -and !(Test-Path "$mods\pebble-shell") -and @(Get-ChildItem "$data\Engine\Mods" -Recurse -Filter 'pebble-shell_*.dll').Count -eq 0)
}
}

if(!$Only -or $Only -eq 'tools'){
'Windhawk 2.0 without its development tools'
Folder -NoTools -Runtime;Reset;$before=Snap
Run --install --test-windhawk-version=2.0.0
Ok 'install: exit code 4, the steps, nothing changed' ($code -eq 4 -and $out -match 'without its development tools' -and $out -match 'Install development tools' -and (Snap) -eq $before -and !(Test-Path "$root\Setup\work"))
Run --dry-run --install --test-windhawk-version=2.0.0
Ok 'dry run: exit code 4 too' ($code -eq 4)
Run --install --test-windhawk-version=2.0.0 --lang=tr
Ok 'in Turkish' ($code -eq 4 -and $out -match 'Windhawk, geli' -and $out -match 'Yeni Mod Olu' -and $out -match '\"Install development tools\" d')  # ASCII parts: the console pipe changes the rest
Run --install --test-windhawk-version=1.7.3
Ok 'Windhawk 1.x without a compiler: broken install, exit code 1' ($code -eq 1 -and $out -match 'compiler is missing')
# Installed with the tools, then the tools are gone: removal still works.
Folder -Runtime;Run --install --test-windhawk-version=2.0.0
Folder -NoTools -Runtime
Run --dry-run --remove --test-windhawk-version=2.0.0
Ok 'dry run of removal works without tools' ($code -eq 0 -and $out -match 'Delete Engine\\Mods\\pebble-shell')
Run --remove --test-windhawk-version=2.0.0
Ok 'removal works without tools' ($code -eq 0 -and !(Test-Path "$mods\pebble-shell"))
}

if(!$Only -or $Only -eq 'window'){
'Window: waiting for the development tools'
Add-Type @'
using System;using System.Text;using System.Runtime.InteropServices;
public static class W2{
 delegate bool P(IntPtr h,IntPtr l);
 [DllImport("user32")]static extern bool EnumWindows(P p,IntPtr l);
 [DllImport("user32")]static extern uint GetWindowThreadProcessId(IntPtr h,out uint p);
 [DllImport("user32",CharSet=CharSet.Unicode)]static extern int GetClassName(IntPtr h,StringBuilder s,int n);
 [DllImport("user32")]public static extern IntPtr GetDlgItem(IntPtr h,int i);
 [DllImport("user32")]public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32",CharSet=CharSet.Unicode)]static extern int GetWindowText(IntPtr h,StringBuilder s,int n);
 public static IntPtr Find(int pid,string cls){IntPtr f=IntPtr.Zero;EnumWindows((h,l)=>{uint p;GetWindowThreadProcessId(h,out p);var s=new StringBuilder(99);GetClassName(h,s,99);if(p==pid&&s.ToString()==cls)f=h;return true;},IntPtr.Zero);return f;}
 public static string Text(IntPtr h){var s=new StringBuilder(99);GetWindowText(h,s,99);return s.ToString();}
}
'@
Folder -NoTools -Runtime;Reset
$p=Start-Process $exe @("--test-root=$root","--test-reg=$reg",'--lang=en',"--test-ini=$ini","--test-source=$src",'--test-windhawk-version=2.0.0','--background') -PassThru
try{
 $h=[IntPtr]::Zero;for($i=0;$i -lt 50 -and $h -eq [IntPtr]::Zero;$i++){Start-Sleep -Milliseconds 100;$h=[W2]::Find($p.Id,'PebbleShellSetup')}
 Start-Sleep -Milliseconds 500
 $btn=[W2]::GetDlgItem($h,101)
 Ok 'main button: Open Windhawk' ([W2]::Text($btn) -eq 'Open Windhawk')
 [void][W2]::PostMessage($h,0x111,[IntPtr]101,[IntPtr]::Zero);Start-Sleep -Milliseconds 300
 Ok 'pressed: trial mode only names what it would open' ($p.HasExited -eq $false)
 Folder -Runtime  # the tools arrive
 for($i=0;$i -lt 50 -and [W2]::Text($btn) -ne 'Install';$i++){Start-Sleep -Milliseconds 100}
 Ok 'sees the tools by itself within 5 s: Install' ([W2]::Text($btn) -eq 'Install')
 [void][W2]::PostMessage($h,0x111,[IntPtr]103,[IntPtr]::Zero)
 Ok 'closes' ($p.WaitForExit(5000))
}finally{if(!$p.HasExited){$p.Kill()}}
}
}finally{
 if(Test-Path $key){Remove-Item $key -Recurse}
 Remove-Item $root,$srcDir -Recurse -Force -ErrorAction SilentlyContinue
}
"$pass passed, $fail failed"
if($fail){exit 1}
