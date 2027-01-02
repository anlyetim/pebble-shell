# The "restart Windhawk" step against a stand-in windhawk.exe (fake-windhawk.cpp). No administrator.
# The real Windhawk is only read (its compiler); it is never stopped or restarted.
# Trial folder and key as in run-tests.ps1. About a minute.
$ErrorActionPreference='Stop'
$exe=(Resolve-Path "$PSScriptRoot\..\dist\PebbleShellWindhawkInstaller.exe").Path
$root="$env:TEMP\PebbleShellSetupTest"
$data="$root\Windhawk"
$keyName='Software\PebbleShellSetupTest'
$key="HKCU:\$keyName\t"
$mods="$key\Engine\Mods"
$fake="$env:TEMP\PebbleShellFakeWindhawk"
$pass=0;$fail=0
function Ok($what,$cond){if($cond){$script:pass++;"  ok    $what"}else{$script:fail++;"  FAIL  $what"}}
function Snap{
 $o=New-Object Collections.Generic.List[string]
 foreach($k in @(Get-Item $key)+@(Get-ChildItem $key -Recurse)){foreach($n in ($k.GetValueNames()|Sort-Object)){$o.Add("V $($k.Name) $n $($k.GetValue($n))")}}
 foreach($f in Get-ChildItem $data -Recurse -File){$o.Add("F $($f.FullName) $((Get-FileHash -LiteralPath $f.FullName).Hash)")}
 ($o|Sort-Object) -join "`n"
}
function Reset{
 if(Test-Path "HKCU:\$keyName"){Remove-Item "HKCU:\$keyName" -Recurse}
 if(Test-Path $root){Remove-Item $root -Recurse -Force}
 New-Item "$data\ModsSource","$data\Engine\Mods\32","$data\Engine\Mods\64",$mods -ItemType Directory -Force|Out-Null
}
function Mode($m){
 foreach($f in 'calls.txt','hung'){Remove-Item "$fake\$f" -ErrorAction SilentlyContinue}
 Set-Content "$fake\mode.txt" $m -NoNewline;Set-Content "$fake\service.txt" 'running 500' -NoNewline
}
function Calls{@(Get-Content "$fake\calls.txt" -ErrorAction SilentlyContinue).Count}
function Left{for($i=0;$i -lt 20;$i++){$n=@(Get-Process windhawk -ErrorAction SilentlyContinue|Where-Object{$_.Path -like "$fake\*"}).Count;if(!$n){return 0};Start-Sleep -Milliseconds 100};$n}  # an ended process can stay listed a moment
function Log{Get-Content "$root\Setup\setup.log" -Raw -Encoding UTF8}
function Run($m){
 Mode $m
 $script:out=(& $exe "--test-root=$root" --test-reg=t --lang=en --install "--test-source=$src" "--test-dlls=$ready" "--test-windhawk=$fake" --test-restart-wait=3000 @args|Out-String);$script:code=$LASTEXITCODE
 $script:log=Log
}

# Stand-in windhawk.exe, with Windhawk's own compiler.
New-Item $fake -ItemType Directory -Force|Out-Null
& "$env:ProgramFiles\Windhawk\Compiler\bin\clang++.exe" --target=x86_64-w64-mingw32 -std=c++23 -Os -s -static -municode "$PSScriptRoot\fake-windhawk.cpp" -o "$fake\windhawk.exe"
if($LASTEXITCODE){throw 'stand-in did not build'}

# One small mod, compiled once; the trials reuse the files.
$srcDir="$env:TEMP\PebbleShellSetupSrc";New-Item $srcDir -ItemType Directory -Force|Out-Null
$src="$srcDir\restart.cpp"
[IO.File]::WriteAllText($src,(@('// ==WindhawkMod==','// @id              pebble-shell','// @name            Stand-in','// @version         1.0','// @include         a.exe','// ==/WindhawkMod==','#include <windows.h>','BOOL Wh_ModInit(){return TRUE;}') -join "`n"),(New-Object Text.UTF8Encoding $false))
Reset
& $exe "--test-root=$root" --test-reg=t --lang=en --install "--test-source=$src"|Out-Null
$ready="$srcDir\ready-restart";New-Item $ready -ItemType Directory -Force|Out-Null
$lib=(Get-ItemProperty "$mods\pebble-shell").LibraryFileName
foreach($b in 32,64){Copy-Item "$data\Engine\Mods\$b\$lib" "$ready\$b.dll" -Force}
Reset;$before=Snap

'Works at once'
Run ok
Ok 'installed' ($code -eq 0 -and (Calls) -eq 1)
Ok 'log: state before and after, exit code' ($log -match 'service before: running, process 500' -and $log -match 'ended with exit code 0' -and $log -match 'service running, process 501')

'Hangs once, then works'
Reset;Run hang-once
Ok 'installed after a second try' ($code -eq 0 -and (Calls) -eq 2)
Ok 'log: timeout apart from exit code' ($log -match 'restart 1: windhawk.exe -restart -tray-only did not end within 3 s' -and $log -match 'still running from Windhawk''s folder: none' -and $log -match 'restart 2: windhawk.exe -restart -tray-only ended with exit code 0')
Ok 'the hung stand-in was ended, nothing left' ((Left) -eq 0)

'Stops the service, then hangs (open Windhawk window)'
Reset;Run hang-stopped
Ok 'installed: the setup started the service itself' ($code -eq 0 -and (Calls) -eq 1 -and $log -match 'service started by this setup: running, process 1000')
Ok 'nothing left' ((Left) -eq 0)

'Hangs always'
Reset;Run hang
Ok 'stopped and put back' ($code -eq 1 -and $before -eq (Snap) -and $out -match 'put back as it was')
Ok 'two tries, then two for going back' ((Calls) -eq 4)
Ok 'reason a user understands, no [1]' ($out -match 'did not start again after the update' -and $out -notmatch '\[\d+\]')
Ok 'nothing left' ((Left) -eq 0)

'Ends with an error'
Reset;Run error
Ok 'stopped and put back' ($code -eq 1 -and $before -eq (Snap))
Ok 'log: exit code 5 and the service state' ($log -match 'ended with exit code 5' -and $log -match 'service now: running, process 500')
Ok 'no Windows error number for it' ($log -notmatch 'Windows error' -and $out -notmatch '\[\d+\]')

'Returns at once, the service comes 4 s later'
Reset;Run late
Ok 'installed, waited for the service' ($code -eq 0 -and (Calls) -eq 1 -and $log -match 'service running, process 501')

'Windhawk 2: -restart-bg'
Reset;Run ok --test-windhawk-version=2.0.0
Ok 'installed with "-restart-bg"' ($code -eq 0 -and (Calls) -eq 1 -and (Get-Content "$fake\args.txt" -Raw) -eq '-restart-bg' -and $log -match 'windhawk\.exe -restart-bg ended with exit code 0' -and $log -match 'service running, process 501')
Reset;Run hang-once --test-windhawk-version=2.0.0
Ok 'a second try, also with "-restart-bg"' ($code -eq 0 -and (Calls) -eq 2 -and $log -match 'restart 1: windhawk\.exe -restart-bg did not end within 3 s')
Ok 'nothing left' ((Left) -eq 0)
Reset;Run ok
Ok 'Windhawk 1.x still "-restart -tray-only"' ($code -eq 0 -and (Get-Content "$fake\args.txt" -Raw) -eq '-restart -tray-only')
Reset;Remove-Item "HKCU:\$keyName" -Recurse -ErrorAction SilentlyContinue;Remove-Item $root,$fake -Recurse -Force -ErrorAction SilentlyContinue
"$pass passed, $fail failed"
if($fail){exit 1}
