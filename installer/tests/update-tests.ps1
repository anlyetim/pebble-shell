# The newest release on GitHub, tried against a stand-in on 127.0.0.1 (fake-github.js). Never goes online.
#   .\update-tests.ps1              trials
#   .\update-tests.ps1 -Pictures X  also the window states, saved in folder X
# Builds a stand-in newer installer (v1.0.9) from a copy of the mod source, in its own folder.
param([string]$Pictures)
$ErrorActionPreference='Stop'
$here=$PSScriptRoot
$exe=(Resolve-Path "$here\..\dist\PebbleShellWindhawkInstaller.exe").Path
$rel=(Get-Item $exe).VersionInfo.ProductVersion
$t="$env:TEMP\PebbleShellUpdateTest";$new="$t\new";$liar="$t\liar";$srv="$t\srv"
$pass=0;$fail=0
function Ok($what,$cond){if($cond){$script:pass++;"  ok    $what"}else{$script:fail++;"  FAIL  $what";"        $($script:out.Trim())"}}
if(Test-Path $t){Remove-Item $t -Recurse -Force}
New-Item $new,$liar,$srv -ItemType Directory|Out-Null

# The stand-in newer release: the same code, named v1.0.9.
$src=if(Test-Path "$here\..\mod-source.txt"){(Get-Content "$here\..\mod-source.txt" -TotalCount 1).Trim()}else{"$here\..\..\pebble-shell.wh.cpp"}
$s=[IO.File]::ReadAllText($src) -replace '(?m)^(\s*constexpr\s+wchar_t\s+kRelease\[\]\s*=\s*L")[^"]*(")','${1}v1.0.9$2'
[IO.File]::WriteAllText("$t\mod.wh.cpp",$s,(New-Object Text.UTF8Encoding $false))
& "$here\..\build.ps1" -ModSource "$t\mod.wh.cpp" -Dist $new|Out-Null
$vi=(Get-Item "$new\PebbleShellWindhawkInstaller.exe").VersionInfo
Ok 'stand-in newer installer built as v1.0.9' ($vi.ProductVersion -eq 'v1.0.9' -and $vi.FileVersion -eq '1.0.9.0')
Copy-Item $exe "$liar\PebbleShellWindhawkInstaller.exe"   # names itself the old release: must be refused

$cfg="$srv\config.json";$log="$srv\requests.log"
function Serve($tag,$mode='ok',$folder=$new){@{tag=$tag;mode=$mode;folder=$folder}|ConvertTo-Json|Set-Content $cfg -Encoding ASCII;Set-Content $log '' -NoNewline}
Serve 'v1.0.9'
$node=Start-Process node @("""$here\fake-github.js""","""$cfg""","""$srv\port""","""$log""") -PassThru -WindowStyle Hidden
for($i=0;$i -lt 50 -and !(Test-Path "$srv\port");$i++){Start-Sleep -Milliseconds 100}
$url="http://127.0.0.1:$(Get-Content "$srv\port")/anlyetim/pebble-shell"
$trial=@("--test-root=$t\root",'--test-reg=u','--lang=en')
function Run{$w=[Diagnostics.Stopwatch]::StartNew();$script:out=(& $exe @trial @args|Out-String);$script:code=$LASTEXITCODE;$script:secs=$w.Elapsed.TotalSeconds}
function Asked($what){@(Get-Content $log|Where-Object{$_ -match $what}).Count}
function Left{@(Get-ChildItem $env:TEMP -Directory -Filter 'PebbleShellUpdate-*' -ErrorAction SilentlyContinue|Where-Object{Test-Path "$($_.FullName)\PebbleShellWindhawkInstaller.exe"}).Count}

try{
'Looking'
Run --check-update "--test-update=$url";Ok "newer on GitHub ($rel < v1.0.9)" ($code -eq 0 -and $out -match "This file has $([regex]::Escape($rel)), the newest on GitHub is v1\.0\.9: newer")
Ok 'generic user agent, no cookies, only the one question' ((Get-Content $log) -join "`n" -match '^GET /anlyetim/pebble-shell/releases/latest ua=PebbleShellInstaller cookie=no$' -and @(Get-Content $log).Count -eq 1)
foreach($x in @(@('v1.0.3r1','newer'),@('v1.0.3r10','newer'),@('v1.0.4','newer'),@('v1.0.2r2','older, not used'),@('v1.0.2r99','older, not used'),@('v1.0r99','older, not used'))){Serve $x[0];Run --check-update "--test-update=$url";Ok "order: $($x[0]) is $($x[1].Split(',')[0]) than $rel" ($code -eq 0 -and $out -match ": $($x[1])")}
Serve $rel;Run --check-update "--test-update=$url";Ok 'the same release' ($code -eq 0 -and $out -match ': the same')
Serve 'v1.0r58';Run --get-update "--test-update=$url";Ok 'older release is never fetched' ($code -eq 0 -and $out -match 'older, not used' -and (Asked 'download') -eq 0)
Serve 'v1.0.9' 'badtag';Run --check-update "--test-update=$url";Ok 'a tag it does not know' ($code -eq 1 -and $out -match 'does not know: nightly')
Run --check-update '--test-update=http://127.0.0.1:9/anlyetim/pebble-shell';Ok "offline (nothing listening), $([int]$secs) s" ($code -eq 1 -and $out -match 'No answer from GitHub' -and $secs -lt 8)
Serve 'v1.0.9' 'slow';Run --check-update "--test-update=$url";Ok "no answer, gives up after $([int]$secs) s" ($code -eq 1 -and $out -match 'No answer from GitHub' -and $secs -lt 12)

'Fetching'
$before=Left
Serve 'v1.0.9' 'wronghash';Run --get-update --dry-run "--test-update=$url";Ok 'wrong SHA-256: not started, nothing saved' ($code -eq 1 -and $out -match 'wrong SHA-256' -and $out -notmatch 'Starting' -and (Left) -eq $before)
Serve 'v1.0.9' 'broken';Run --get-update --dry-run "--test-update=$url";Ok 'download that stops half way' ($code -eq 1 -and $out -match 'not completed' -and (Left) -eq $before)
Serve 'v1.0.9' 'ok' $liar;Run --get-update --dry-run "--test-update=$url";Ok "right hash, but the file is $rel, not v1.0.9" ($code -eq 1 -and $out -match 'not the installer of v1\.0\.9' -and (Left) -eq $before)
Serve 'v1.0.9';Run --get-update --dry-run "--test-update=$url"
Ok 'newer: downloaded, checked, started; it does the work' ($code -eq 0 -and $out -match 'Downloaded and checked v1\.0\.9' -and $out -match 'Pebble Shell v1\.0\.9')
Ok 'no loop: the started one did not look again' ((Asked 'releases/latest') -eq 1)
Ok 'only the release''s own files' (@(Get-Content $log|Where-Object{$_ -and $_ -notmatch '^GET (/anlyetim/pebble-shell/releases/(latest|download/v1\.0\.9/(SHA256SUMS\.txt|PebbleShellWindhawkInstaller\.exe))|/storage/(SHA256SUMS\.txt|PebbleShellWindhawkInstaller\.exe)) ua=PebbleShellInstaller cookie=no$'}).Count -eq 0)
Serve 'v1.0.9';$script:out=(& "$new\PebbleShellWindhawkInstaller.exe" @trial --no-update --check-update "--test-update=$url"|Out-String);$code=$LASTEXITCODE
Ok '--no-update never asks' ($code -eq 2 -and (Asked 'GET') -eq 0)

'Never online by accident'
Run --check-update;Ok 'trial without --test-update does not go online' ($code -eq 2)
$script:out=(& $exe --check-update "--test-update=$url"|Out-String);Ok 'a stand-in only in trial mode' ($LASTEXITCODE -eq 2 -and (Asked 'GET') -eq 0)
Run --check-update '--test-update=http://example.com/x';Ok 'stand-in only on 127.0.0.1' ($code -eq 2)
Ok 'the address is fixed in the file' ((Select-String -Path "$here\..\src\latest.h" -SimpleMatch 'L"https://github.com/anlyetim/pebble-shell"') -ne $null)

'Window'
foreach($l in (& "$here\window.ps1" -Out ($(if($Pictures){$Pictures}else{"$t\pics"})) -Update $url -Config $cfg -Newer $new)){if($l -like 'CHECK *'){$c=$l.Substring(6) -split '\|';$script:out="got: $($c[2])";Ok $c[0] ($c[1] -eq $c[2])}else{"        $l"}}
}finally{
 if(!$node.HasExited){$node.Kill()}
 Get-Process PebbleShellWindhawkInstaller -ErrorAction SilentlyContinue|Where-Object{$_.Path -like "$env:TEMP\PebbleShellUpdate-*"}|Stop-Process
 Start-Sleep -Milliseconds 300
 Get-ChildItem $env:TEMP -Directory -Filter 'PebbleShellUpdate-*'|Remove-Item -Recurse -Force -ErrorAction SilentlyContinue
 Remove-Item HKCU:\Software\PebbleShellSetupTest -Recurse -ErrorAction SilentlyContinue
 Remove-Item $t -Recurse -Force -ErrorAction SilentlyContinue
}
"`n$pass passed, $fail failed"
exit [int]($fail -gt 0)
