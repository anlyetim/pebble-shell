# Builds PebbleShellWindhawkInstaller.exe with the compiler that comes with Windhawk. Installs nothing.
#   .\build.ps1                          the mod in the folder above (or the path in mod-source.txt)
#   .\build.ps1 -ModSource C:\x.wh.cpp   another source
param(
 [string]$ModSource,
 [string]$Windhawk="$env:ProgramFiles\Windhawk",
 [switch]$UpdateReadme,  # writes the new SHA-256 into the README files
 [string]$Dist          # another output folder (the tests build a stand-in newer installer)
)
$ErrorActionPreference='Stop'
$here=$PSScriptRoot
if(!$ModSource){$ModSource=if(Test-Path "$here\mod-source.txt"){(Get-Content "$here\mod-source.txt" -Encoding UTF8 -TotalCount 1).Trim()}else{"$here\..\pebble-shell.wh.cpp"}}
$obj="$here\obj"
$dist=if($Dist){$Dist}else{"$here\dist"}
$clang="$Windhawk\Compiler\bin\clang++.exe"
if(!(Test-Path -LiteralPath $clang)){throw "Windhawk's compiler was not found: $clang"}
New-Item -ItemType Directory -Force $obj,$dist | Out-Null

# A copy first: the mod may be edited while this runs.
Copy-Item -LiteralPath $ModSource "$obj\mod.wh.cpp" -Force
$mod=[IO.File]::ReadAllBytes("$obj\mod.wh.cpp")
$head=[Text.Encoding]::UTF8.GetString($mod,0,[Math]::Min(8192,$mod.Length))
if($head -notmatch '(?m)^//\s+@id\s+pebble-shell\s*$'){throw 'The source is not pebble-shell'}
if($head -notmatch '(?m)^//\s+@version\s+(\d+)\.(\d+)(?:\.(\d+))?'){throw 'The source has no version'}
$ver=@([int]$Matches[1],[int]$Matches[2],[int]('0'+$Matches[3]),0)
# The release name, written once in the mod: constexpr wchar_t kRelease[] = L"v1.0.1"; (before: L"v1.0r58")
$all=[Text.Encoding]::UTF8.GetString($mod)
$found=[regex]::Matches($all,'(?m)^\s*constexpr\s+wchar_t\s+kRelease\[\]\s*=\s*L"(v\d+\.\d+(?:r\d+|\.\d+(?:r\d+)?))"\s*;')
if($found.Count -ne 1){throw "The source must have exactly one line  constexpr wchar_t kRelease[] = L""v1.0.1"";  (found $($found.Count))"}
$release=$found[0].Groups[1].Value
# Windows file version from the release name: v1.0r58 1.0.0.58, v1.0.1 1.0.1.0, v1.0.1r1 1.0.1.1
$m=[regex]::Match($release,'^v(\d+)\.(\d+)(?:r(\d+)|\.(\d+)(?:r(\d+))?)$')
$ver=@([int]$m.Groups[1].Value,[int]$m.Groups[2].Value,[int]('0'+$m.Groups[4].Value),[int]('0'+$m.Groups[3].Value+$m.Groups[5].Value))
$known=(Get-Content "$here\src\releases.txt" -Encoding UTF8|Where-Object{$_ -match '^[0-9a-f]{64} v'}) -join '\n'
[IO.File]::WriteAllText("$obj\release.h","// Written by build.ps1.`n#define PEBBLE_RELEASE L""$release""`ninline const char* kKnownReleases = ""$known\n"";`n")


# Resources, written as a .res file (Windhawk's compiler has no resource compiler).
$res=New-Object IO.MemoryStream
$w=New-Object IO.BinaryWriter $res
function Pad($s){while($s.Length%4){$s.WriteByte(0)}}
function Add-Res($type,$name,[byte[]]$data){
 $h=New-Object IO.MemoryStream;$b=New-Object IO.BinaryWriter $h
 $b.Write([uint32]$data.Length);$b.Write([uint32]0)
 foreach($id in $type,$name){
  if($id -is [string]){$b.Write([Text.Encoding]::Unicode.GetBytes($id+"`0"))}else{$b.Write([uint16]0xFFFF);$b.Write([uint16]$id)}
 }
 Pad $h
 $b.Write([uint32]0);$b.Write([uint16]0x30);$b.Write([uint16]0x409);$b.Write([uint32]0);$b.Write([uint32]0)
 $a=$h.ToArray();[BitConverter]::GetBytes([uint32]$a.Length).CopyTo($a,4)
 $w.Write($a);$w.Write($data);$w.Flush();Pad $res
}
Add-Res 0 0 ([byte[]]@())
Add-Res 24 1 ([IO.File]::ReadAllBytes("$here\src\setup.manifest"))
Add-Res 10 'MODSOURCE' $mod

$ico=[IO.File]::ReadAllBytes("$here\src\setup.ico")
$n=[BitConverter]::ToUInt16($ico,4)
$group=New-Object IO.MemoryStream
$group.Write($ico,0,6)
for($i=0;$i -lt $n;$i++){
 $e=6+16*$i
 $size=[BitConverter]::ToInt32($ico,$e+8);$off=[BitConverter]::ToInt32($ico,$e+12)
 Add-Res 3 ($i+1) ([byte[]]$ico[$off..($off+$size-1)])
 $group.Write($ico,$e,12);$group.Write([BitConverter]::GetBytes([uint16]($i+1)),0,2)
}
Add-Res 14 1 $group.ToArray()

function Block([string]$key,[byte[]]$value,[int]$count,[int]$text,[object[]]$kids){
 $m=New-Object IO.MemoryStream;$b=New-Object IO.BinaryWriter $m
 $b.Write([uint16]0);$b.Write([uint16]$count);$b.Write([uint16]$text);$b.Write([Text.Encoding]::Unicode.GetBytes($key+"`0"));Pad $m
 if($value){$b.Write($value)}
 foreach($k in $kids){Pad $m;$b.Write([byte[]]$k)}
 $a=$m.ToArray();[BitConverter]::GetBytes([uint16]$a.Length).CopyTo($a,0);,$a
}
$v=$ver -join '.'
$fixed=New-Object IO.MemoryStream;$b=New-Object IO.BinaryWriter $fixed
foreach($x in 0xFEEF04BDL,0x10000L,(($ver[0]*65536)+$ver[1]),(($ver[2]*65536)+$ver[3]),(($ver[0]*65536)+$ver[1]),(($ver[2]*65536)+$ver[3]),0x3FL,0L,0x40004L,1L,0L,0L,0L){$b.Write([uint32]$x)}
$strings=[ordered]@{CompanyName='moksha';FileDescription="Pebble Shell Windhawk Installer, installs $release";FileVersion=$v;InternalName='PebbleShellWindhawkInstaller';LegalCopyright='GPL-3.0, moksha';OriginalFilename='PebbleShellWindhawkInstaller.exe';ProductName='Pebble Shell';ProductVersion=$release}
$kids=foreach($k in $strings.Keys){$s=$strings[$k];,(Block $k ([Text.Encoding]::Unicode.GetBytes($s+"`0")) ($s.Length+1) 1 @())}
$table=Block '040904B0' $null 0 1 $kids
$sfi=Block 'StringFileInfo' $null 0 1 @(,$table)
$vfi=Block 'VarFileInfo' $null 0 1 @(,(Block 'Translation' ([byte[]](9,4,0xB0,4)) 4 0 @()))
Add-Res 16 1 (Block 'VS_VERSION_INFO' $fixed.ToArray() 52 0 @($sfi,$vfi))
[IO.File]::WriteAllBytes("$obj\setup.res",$res.ToArray())

# Static: the .exe needs only what comes with Windows.
$out="$dist\PebbleShellWindhawkInstaller.exe"
& $clang --target=x86_64-w64-mingw32 -std=c++23 -Os -s -static -mwindows -municode -DUNICODE -D_UNICODE -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -DNTDDI_VERSION=0x0A000008 `
 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-parameter -ffunction-sections "-Wl,--gc-sections,--delayload=version.dll,--delayload=bcrypt.dll,--delayload=d2d1.dll,--delayload=dwrite.dll,--delayload=dwmapi.dll,--delayload=winhttp.dll" `
 -include "$obj\release.h"  "$here\src\setup.cpp" "$obj\setup.res" -lcomctl32 -lshell32 -lole32 -luuid -ladvapi32 -luser32 -lgdi32 -lversion -lbcrypt -ld2d1 -ldwrite -ldwmapi -lwinhttp -ldelayimp -o $out
if($LASTEXITCODE){throw "The compiler failed ($LASTEXITCODE)"}
# The setup must understand this source. Found out here, not on someone's computer.
$check=& $out --dry-run --lang=en "--test-root=$obj\none" --test-reg=build | Out-String
if($LASTEXITCODE){Remove-Item -LiteralPath $out;throw "The setup cannot read this source: $check"}
$hash=(Get-FileHash $out).Hash.ToLower()
[IO.File]::WriteAllText("$dist\PebbleShellWindhawkInstaller.exe.sha256","$hash  PebbleShellWindhawkInstaller.exe`n")
if($UpdateReadme){foreach($r in "$here\README.md","$here\README.tr.md"){
 $t=[IO.File]::ReadAllText($r)
 [IO.File]::WriteAllText($r,[regex]::Replace($t,"SHA-256: ``[^``]*``","SHA-256: ``$hash``"))
 $t=[IO.File]::ReadAllText($r);[IO.File]::WriteAllText($r,[regex]::Replace($t,"\*\*(1\.0 \u00B7 r\d+|v\d+\.\d+(?:r\d+|\.\d+(?:r\d+)?))\*\*","**$release**"))
}}
"Built $out"
"Size     $((Get-Item $out).Length) bytes"
"SHA-256  $hash"
"Mod      $release ($v), SHA-256 $((Get-FileHash "$obj\mod.wh.cpp").Hash.ToLower())"
