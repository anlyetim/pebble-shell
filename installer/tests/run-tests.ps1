# Trials in a folder and a key of their own (HKCU\Software\PebbleShellSetupTest). No administrator.
# The real Windhawk is only read: its compiler and its windhawk.ini.
#   .\run-tests.ps1          small stand-in mod
#   .\run-tests.ps1 -Real    only the real Pebble Shell code (about 30 s, 1.2 GB)
# One trial at a time. The failure trials reuse files compiled once, so they are quick.
param([switch]$Real)
$ErrorActionPreference='Stop'
$exe=(Resolve-Path "$PSScriptRoot\..\dist\PebbleShellWindhawkInstaller.exe").Path
$root="$env:TEMP\PebbleShellSetupTest"
$data="$root\Windhawk"
$keyName='Software\PebbleShellSetupTest'
$key="HKCU:\$keyName\t"
$mods="$key\Engine\Mods"
$pass=0;$fail=0
function Ok($what,$cond){if($cond){$script:pass++;"  ok    $what"}else{$script:fail++;"  FAIL  $what"}}
function Run{$script:out=(& $exe "--test-root=$root" --test-reg=t --lang=en @args|Out-String);$script:code=$LASTEXITCODE}

function Source($file,$version,$settings,$body){
 $s=@("// ==WindhawkMod==","// @id              pebble-shell","// @name            Stand-in","// @version         $version","// @include         a.exe","// @include         b.exe","// @exclude         *\Games\*","// @compilerOptions -luser32 -Wl,--export-all-symbols","// ==/WindhawkMod==","","// ==WindhawkModSettings==","/*")+$settings+@("*/","// ==/WindhawkModSettings==","#include <string>",$body)
 [IO.File]::WriteAllText($file,($s -join "`n"),(New-Object Text.UTF8Encoding $false))
}
# Every value, type and permission in the trial key, and every file with its hash.
function Snap{
 $o=New-Object Collections.Generic.List[string]
 $keys=@(Get-Item $key)+@(Get-ChildItem $key -Recurse)
 foreach($k in $keys){
  $o.Add("K $($k.Name) $((Get-Acl $k.PSPath).Sddl)")
  foreach($n in ($k.GetValueNames()|Sort-Object)){$v=$k.GetValue($n,$null,'DoNotExpandEnvironmentNames');if($v -is [byte[]]){$v=[Convert]::ToBase64String($v)};$o.Add("V $($k.Name) $n $($k.GetValueKind($n)) $v")}
 }
 foreach($f in Get-ChildItem $data -Recurse -File){$o.Add("F $($f.FullName) $((Get-FileHash -LiteralPath $f.FullName).Hash)")}
 ($o|Sort-Object) -join "`n"
}
function Reset{
 if(Test-Path "HKCU:\$keyName"){Remove-Item "HKCU:\$keyName" -Recurse}
 if(Test-Path $root){Remove-Item $root -Recurse -Force}
 New-Item "$data\ModsSource","$data\Engine\Mods\32","$data\Engine\Mods\64" -ItemType Directory|Out-Null
 # Another mod that must never change, with a name close to ours.
 New-Item "$mods\pebble-shell-test\Settings","$key\Engine\ModsWritable\pebble-shell-test" -Force|Out-Null
 New-ItemProperty "$mods\pebble-shell-test" LibraryFileName -Value 'pebble-shell-test_1.0_315174.dll'|Out-Null
 New-ItemProperty "$mods\pebble-shell-test" Disabled -PropertyType DWord -Value 1|Out-Null
 Set-Content "$data\Engine\Mods\64\pebble-shell-test_1.0_315174.dll" 'other'
 Set-Content "$data\ModsSource\pebble-shell-test.wh.cpp" 'other'
}
function Lib{(Get-ItemProperty "$mods\pebble-shell").LibraryFileName}
function Dlls{@(Get-ChildItem "$data\Engine\Mods" -Recurse -Filter 'pebble-shell_*.dll').Count}
function Others{(Snap) -split "`n"|Where-Object{$_ -match 'pebble-shell-test'}|Out-String}

New-Item "$env:TEMP\PebbleShellSetupSrc" -ItemType Directory -Force|Out-Null
$src="$env:TEMP\PebbleShellSetupSrc"
$body='BOOL Wh_ModInit(){std::wstring s=WH_MOD_ID;Wh_Log(L"%s",s.c_str());return TRUE;}'
Source "$src\v1.cpp" '1.0' @('- on: true','- size: 10','- name: "A \"b\" \u00e7"','- list:','  - - app: x','    - show: 1') $body
Source "$src\v2.cpp" '1.1' @('- on: false','- size: 99','- name: other','- list:','  - - app: y','    - show: 2','    - more: z','- fresh: hello') $body
Source "$src\bad.cpp" '1.2' @('- on: true') 'int x = nothing_here;'
Source "$src\yaml.cpp" '1.2' @('- on: [1, 2]') $body

if(!$Real){
'New install'
Reset;$others=Others
Run --install "--test-source=$src\v1.cpp"
Ok 'exit code 0' ($code -eq 0)
$ready="$src\ready";New-Item $ready -ItemType Directory -Force|Out-Null
foreach($b in 32,64){Copy-Item "$data\Engine\Mods\$b\$(Lib)" "$ready\$b.dll" -Force}
$m=Get-ItemProperty "$mods\pebble-shell";$s=Get-Item "$mods\pebble-shell\Settings"
Ok 'file name form' ($m.LibraryFileName -match '^pebble-shell_1\.0_\d{6}\.dll$')
Ok 'both DLLs' ((Test-Path "$data\Engine\Mods\32\$($m.LibraryFileName)") -and (Test-Path "$data\Engine\Mods\64\$($m.LibraryFileName)"))
Ok 'include, exclude, version, on' ($m.Include -eq 'a.exe|b.exe' -and $m.Exclude -eq '*\Games\*' -and $m.Version -eq '1.0' -and $m.Disabled -eq 0 -and $m.Architecture -eq '')
# Which release is installed: from its kRelease line, from a published source's SHA-256, or neither.
$rel=(Get-Item $exe).VersionInfo.ProductVersion
$ms="$data\ModsSource\pebble-shell.wh.cpp";$keep=[IO.File]::ReadAllBytes($ms)
$repo=if(Test-Path "$PSScriptRoot\..\..\.git"){"$PSScriptRoot\..\.."}else{"$PSScriptRoot\..\..\pebble-shell"};cmd /c "git -C ""$repo"" show v1.0-r49:pebble-shell.wh.cpp > ""$ms"" 2>nul"
if($LASTEXITCODE -eq 0){[IO.File]::WriteAllText($ms,([IO.File]::ReadAllText($ms) -replace "`r?`n","`r`n"));Run --dry-run --install;Ok 'names r49 by its hash, also with CRLF' ($out -match 'update from v1\.0r49')}else{'  skip  r49 by hash (no pebble-shell repository beside)'}
[IO.File]::WriteAllText($ms,"x`nconstexpr wchar_t kRelease[] = L""v1.0r99"";`n");Run --dry-run --install;Ok 'names it by its kRelease line' ($out -match 'update from v1\.0r99')
[IO.File]::WriteAllText($ms,"x`nconstexpr wchar_t kRelease[] = L""$rel"";`n");Run --dry-run --install;Ok 'same release is installed already' ($out -match 'installed already, install again over')
[IO.File]::WriteAllText($ms,"x`nconstexpr wchar_t kRelease[] = L""v9.9.9"";`n");Run --dry-run --install;Ok 'newer installed release is named' ($out -match 'older than the installed v9\.9\.9')
[IO.File]::WriteAllText($ms,"x`nconstexpr wchar_t kRelease[] = L""v1.0.1r1"";`n");Run --dry-run --install;Ok 'v1.0.1r1 is newer than v1.0.1' ($rel -ne 'v1.0.1' -or $out -match 'older than the installed v1\.0\.1r1')
[IO.File]::WriteAllText($ms,"unknown");Run --dry-run --install;Ok 'unknown source is an older version' ($out -match 'update from an older version')
[IO.File]::WriteAllBytes($ms,$keep)
Ok 'settings' ($s.GetValue('on') -eq 1 -and $s.GetValueKind('on') -eq 'DWord' -and $s.GetValue('size') -eq 10 -and $s.GetValue('name') -eq "A `"b`" $([char]0xe7)" -and $s.GetValue('list[0].app') -eq 'x' -and $s.GetValue('list[0].show') -eq 1 -and $s.ValueCount -eq 5)
Ok 'source is byte for byte' ((Get-FileHash "$data\ModsSource\pebble-shell.wh.cpp").Hash -eq (Get-FileHash "$src\v1.cpp").Hash)
Ok 'compiler libraries' ((Test-Path "$data\Engine\Mods\32\libc++.whl") -and (Test-Path "$data\Engine\Mods\64\windhawk-mod-shim.dll"))
Ok 'no work or backup left' (!(Test-Path "$root\Setup\work") -and !(Test-Path "$root\Setup\backup"))
$log=Get-Content "$root\Setup\setup.log" -Raw
Ok 'log names no user' ($log -notmatch [regex]::Escape("\$env:USERNAME\") -and $log -notmatch [regex]::Escape($env:COMPUTERNAME))
Ok 'other mod untouched' ($others -eq (Others))

'Update'
Set-ItemProperty "$mods\pebble-shell\Settings" size 42
Remove-ItemProperty "$mods\pebble-shell\Settings" on
New-Item "$key\Engine\ModsWritable\pebble-shell\LocalStorage" -Force|Out-Null
New-ItemProperty "$key\Engine\ModsWritable\pebble-shell\LocalStorage" settingsPanel -Value "a`tb"|Out-Null
$first=Lib;$w0=(Snap) -split "`n"|Where-Object{$_ -match 'ModsWritable'}|Out-String
Run --install "--test-source=$src\v2.cpp"
$s=Get-Item "$mods\pebble-shell\Settings"
Ok 'exit code 0' ($code -eq 0)
Ok 'changed setting kept' ($s.GetValue('size') -eq 42)
Ok 'missing setting keeps the old default' ($s.GetValue('on') -eq 1)
Ok 'new setting added' ($s.GetValue('fresh') -eq 'hello')
Ok 'existing list not extended' ($null -eq $s.GetValue('list[0].more') -and $s.GetValue('list[0].app') -eq 'x')
Ok 'new file name, old file kept' ((Lib) -match '_1\.1_' -and (Test-Path "$data\Engine\Mods\64\$first"))
Ok 'the mod''s own data untouched' ($w0 -eq ((Snap) -split "`n"|Where-Object{$_ -match 'ModsWritable'}|Out-String))
Run --install "--test-source=$src\v2.cpp"
Ok 'third time: only two versions stay' ((Dlls) -eq 4 -and !(Test-Path "$data\Engine\Mods\64\$first"))

'Nothing changes when it cannot start'
$before=Snap
Run --install "--test-source=$src\bad.cpp";Ok 'code that does not compile' ($code -eq 1 -and $before -eq (Snap) -and $out -match 'could not be compiled')
Run --install "--test-source=$src\yaml.cpp";Ok 'settings it does not understand' ($code -eq 1 -and $before -eq (Snap))
Run --install --test-arch=x86;Ok '32-bit Windows stops' ($code -eq 1 -and $before -eq (Snap) -and $out -match '64-bit Windows')
[IO.File]::WriteAllText("$src\windhawk.ini","[Storage]`r`nPortable=1`r`n")
Run --install "--test-ini=$src\windhawk.ini";Ok 'portable Windhawk stops' ($code -eq 1 -and $before -eq (Snap) -and $out -match 'portable')
Run --install "--test-ini=$src\missing.ini";Ok 'no Windhawk stops, names the site' ($code -eq 1 -and $before -eq (Snap) -and $out -match 'windhawk\.net')
Run --remove --dry-run;Ok 'dry run' ($code -eq 0 -and $before -eq (Snap))

'Broken half way: update'
$steps='libs','dll32','dll64','source','settings','local','config','activate','restart'
foreach($p in $steps){Run --install "--test-source=$src\v1.cpp" "--test-dlls=$ready" "--fail-at=$p";Ok "failure at $p" ($code -eq 1 -and $before -eq (Snap) -and $out -match 'put back as it was')}
foreach($p in $steps){
 Run --install "--test-source=$src\v1.cpp" "--test-dlls=$ready" "--kill-at=$p";$killed=$code
 # The next start goes back first; this one then stops at the settings.
 Run --install "--test-source=$src\yaml.cpp"
 Ok "power cut at $p" ($killed -eq 99 -and $before -eq (Snap) -and !(Test-Path "$root\Setup\backup\pending"))
}
$f=[IO.File]::Open("$data\ModsSource\pebble-shell.wh.cpp",'Open','Read','Read')
Run --install "--test-source=$src\v1.cpp";$f.Close();Ok 'source file held open by another program' ($code -eq 1 -and $before -eq (Snap))
Set-Content "$data\Engine\Mods\64\libc++.whl" 'older';$before=Snap
Run --install "--test-source=$src\v1.cpp" "--test-dlls=$ready" --fail-at=restart;Ok 'older compiler library comes back' ($code -eq 1 -and $before -eq (Snap))

'Broken half way: remove'
foreach($p in 'unkey','unsource','restart','unstate'){Run --remove "--fail-at=$p";Ok "failure at $p" ($code -eq 1 -and $before -eq (Snap))}
foreach($p in 'unkey','unsource','restart','unstate'){Run --remove "--kill-at=$p";$k=$code;Run --install "--test-source=$src\yaml.cpp";Ok "power cut at $p" ($k -eq 99 -and $before -eq (Snap))}

'Remove'
Run --remove
Ok 'exit code 0' ($code -eq 0)
Ok 'nothing of ours left' (!(Test-Path "$mods\pebble-shell") -and !(Test-Path "$key\Engine\ModsWritable\pebble-shell") -and (Dlls) -eq 0 -and !(Test-Path "$data\ModsSource\pebble-shell.wh.cpp"))
Ok 'other mod untouched' ($others -eq (Others))
Run --remove;Ok 'second time says not installed' ($code -eq 1 -and $out -match 'not installed')

'Broken half way: new install'
Reset;$before=Snap
foreach($p in $steps){Run --install "--test-source=$src\v1.cpp" "--test-dlls=$ready" "--fail-at=$p";Ok "failure at $p" ($code -eq 1 -and $before -eq (Snap))}

'Copy pasted by hand (local@pebble-shell)'
Reset
New-Item "$mods\local@pebble-shell\Settings" -Force|Out-Null
New-ItemProperty "$mods\local@pebble-shell" LibraryFileName -Value 'local@pebble-shell_1.0_111111.dll'|Out-Null
New-ItemProperty "$mods\local@pebble-shell" Disabled -PropertyType DWord -Value 0|Out-Null
New-ItemProperty "$mods\local@pebble-shell\Settings" size -PropertyType DWord -Value 77|Out-Null
$before=Snap
Run --install "--test-source=$src\v1.cpp" "--test-dlls=$ready" --fail-at=activate;Ok 'failure turns it on again' ($code -eq 1 -and $before -eq (Snap))
Run --install "--test-source=$src\v1.cpp"
Ok 'turned off, settings taken over' ($code -eq 0 -and (Get-ItemProperty "$mods\local@pebble-shell").Disabled -eq 1 -and (Get-ItemProperty "$mods\pebble-shell\Settings").size -eq 77 -and (Get-ItemProperty "$mods\pebble-shell\Settings").on -eq 1)

}else{
 'The real Pebble Shell code'
 Reset;Run --install
 Ok 'exit code 0' ($code -eq 0)
 Ok 'both DLLs' ((Dlls) -eq 2)
 (Get-Content "$root\Setup\setup.log"|Select-String 'bit:|compiled|settings:')|ForEach-Object{"        $_"}
 Get-ChildItem "$data\Engine\Mods" -Recurse -Filter 'pebble-shell_*.dll'|Copy-Item -Destination {"$src\real-$($_.Directory.Name).dll"}
}
Remove-Item "HKCU:\$keyName" -Recurse
Remove-Item $root -Recurse -Force
"`n$pass passed, $fail failed"
exit [int]($fail -gt 0)
