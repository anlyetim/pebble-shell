# Opens the window off screen in trial mode, presses its buttons and saves pictures.
param([Parameter(Mandatory)][string]$Out,[switch]$Pictures,  # -Pictures: only the ones for the README, both languages
 [string]$Update,[string]$Config,[string]$Newer)  # from update-tests.ps1: the stand-in for GitHub, its config.json, the v1.0.1r2 folder
$ErrorActionPreference='Stop'
Add-Type -ReferencedAssemblies System.Drawing @'
using System;using System.Text;using System.Drawing;using System.Collections.Generic;using System.Runtime.InteropServices;
public static class W{
 delegate bool P(IntPtr h,IntPtr l);
 [DllImport("user32")]static extern bool EnumWindows(P p,IntPtr l);
 [DllImport("user32")]static extern uint GetWindowThreadProcessId(IntPtr h,out uint p);
 [DllImport("user32",CharSet=CharSet.Unicode)]static extern int GetClassName(IntPtr h,StringBuilder s,int n);
 [DllImport("user32")]static extern bool PrintWindow(IntPtr h,IntPtr d,uint f);
 [DllImport("user32")]static extern bool GetWindowRect(IntPtr h,out RECT r);
 [DllImport("user32")]public static extern IntPtr GetDlgItem(IntPtr h,int i);
 [DllImport("user32")]public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32")]public static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32")]public static extern bool SetProcessDPIAware();
 [DllImport("user32",CharSet=CharSet.Unicode)]public static extern int GetWindowText(IntPtr h,StringBuilder s,int n);
 struct RECT{public int l,t,r,b;}
 public static IntPtr Find(int pid,string cls){IntPtr f=IntPtr.Zero;EnumWindows((h,l)=>{uint p;GetWindowThreadProcessId(h,out p);var s=new StringBuilder(99);GetClassName(h,s,99);if(p==pid&&s.ToString()==cls)f=h;return true;},IntPtr.Zero);return f;}
 public static string Text(IntPtr h){var s=new StringBuilder(99);GetWindowText(h,s,99);return s.ToString();}
 public static void Shot(IntPtr h,string file){RECT r;GetWindowRect(h,out r);using(var b=new Bitmap(r.r-r.l,r.b-r.t)){using(var g=Graphics.FromImage(b)){var d=g.GetHdc();PrintWindow(h,d,2);g.ReleaseHdc(d);}b.Save(file);}}
}
'@
[void][W]::SetProcessDPIAware()
$exe=(Resolve-Path "$PSScriptRoot\..\dist\PebbleShellWindhawkInstaller.exe").Path
$root="$env:TEMP\PebbleShellSetupWindow";$src="$env:TEMP\PebbleShellSetupSrc"
New-Item $Out -ItemType Directory -Force|Out-Null
# Rounded corners and the thin border that Windows draws around the real window.
function Pic($name){
 [W]::Shot($h,"$Out\raw.png");$b=[Drawing.Image]::FromStream((New-Object IO.MemoryStream (,[IO.File]::ReadAllBytes("$Out\raw.png"))));$w=$b.Width;$t=$b.Height;$r=24
 $o=New-Object Drawing.Bitmap $w,$t;$g=[Drawing.Graphics]::FromImage($o);$g.SmoothingMode='AntiAlias';$g.PixelOffsetMode='HighQuality'
 $p2=New-Object Drawing.Drawing2D.GraphicsPath
 foreach($a in @(1,1,180),@(($w-$r-2),1,270),@(($w-$r-2),($t-$r-2),0),@(1,($t-$r-2),90)){$p2.AddArc($a[0],$a[1],$r,$r,$a[2],90)};$p2.CloseFigure()
 $g.FillPath((New-Object Drawing.TextureBrush $b),$p2);$g.DrawPath((New-Object Drawing.Pen ([Drawing.ColorTranslator]::FromHtml('#4A4458')),2),$p2)
 $g.Dispose();$b.Dispose();$o.Save("$Out\$name.png");$o.Dispose();Remove-Item "$Out\raw.png"
}
function Open($a){
 $script:p=Start-Process $exe (@("--test-root=$root",'--test-reg=w','--background')+$a) -PassThru
 for($i=0;$i -lt 50 -and !($script:h=[W]::Find($p.Id,'PebbleShellSetup')) -or $h -eq 0;$i++){Start-Sleep -Milliseconds 100}
 Start-Sleep -Milliseconds 300
}
function Press($id){[void][W]::PostMessage($h,0x111,[IntPtr]$id,[IntPtr]::Zero)}
function WaitEnd{for($i=0;$i -lt 150 -and [W]::Text([W]::GetDlgItem($h,103)) -notin 'Close','Kapat';$i++){Start-Sleep -Milliseconds 100}}
function Close{Press 103;if(!$p.WaitForExit(5000)){"did not close";$p.Kill()}}
$fast="--test-source=$src\v1.cpp"
$made=!(Test-Path $src);New-Item $src -ItemType Directory -Force|Out-Null
[IO.File]::WriteAllText("$src\v1.cpp","// ==WindhawkMod==`n// @id pebble-shell`n// @version 1.0`n// @include a.exe`n// ==/WindhawkMod==`nBOOL Wh_ModInit(){return TRUE;}`n")
[IO.File]::WriteAllText("$src\windhawk.ini","[Storage]`r`nPortable=1`r`n")
try{
 if($Update){
  function Serve($tag,$mode){@{tag=$tag;mode=$mode;folder=$Newer}|ConvertTo-Json|Set-Content $Config -Encoding ASCII}
  $u="--test-update=$Update";$rel=(Get-Item $exe).VersionInfo.ProductVersion
  # The answer comes while "Remove Pebble Shell?" is open: the question stays, the news shows on going back.
  $a=@('--lang=en','--test-dpi=144',$fast,$u);Serve 'v1.0.1r2' 'slow';Open $a;Press 101;Start-Sleep -Milliseconds 150;WaitEnd;Close
  Serve 'v1.0.1r2' 'late';Open $a;Press 102;Start-Sleep 4;"CHECK late answer keeps the question|Remove|"+[W]::Text([W]::GetDlgItem($h,101));Pic 'up-confirm-late-en';Press 103;Start-Sleep -Milliseconds 400;"CHECK late answer shown on going back|Get v1.0.1r2|"+[W]::Text([W]::GetDlgItem($h,101));Pic 'up-confirm-back-en';Close
  Serve 'v1.0.1r2' 'slow';Open $a;Press 102;Start-Sleep 7;"CHECK 6 s timer keeps the question|Remove|"+[W]::Text([W]::GetDlgItem($h,101));Press 103;Start-Sleep -Milliseconds 400;"CHECK timer note shown on going back|Update|"+[W]::Text([W]::GetDlgItem($h,101));Close
  Remove-Item HKCU:\Software\PebbleShellSetupTest -Recurse -ErrorAction SilentlyContinue;Remove-Item $root -Recurse -Force -ErrorAction SilentlyContinue
  foreach($l in 'en','tr'){
   $a=@("--lang=$l",'--test-dpi=144',$fast,$u)
   Serve 'v1.0.1r2' 'slow';Open $a;Pic "up-looking-$l";Start-Sleep 7;Pic "up-noanswer-$l";Close
   Serve 'v1.0.1r2' 'ok';Open $a;Start-Sleep 1;Pic "up-newer-$l";Close
   Serve $rel 'ok';Open $a;Start-Sleep 1;Pic "up-newest-$l";Close
   Serve 'v1.0.1r2' 'wronghash';Open $a;Start-Sleep 1;Press 101;Start-Sleep 2;Pic "up-wronghash-$l";Close
   Serve 'v1.0.1r2' 'slowfile';Open $a;Start-Sleep 1;Press 101;Start-Sleep 2;Pic "up-downloading-$l"
   if(!$p.WaitForExit(15000)){"did not hand over";$p.Kill()}
   # The started v1.0.1r2 installer, in the same trial folder and language.
   for($i=0;$i -lt 50 -and !($q=Get-Process PebbleShellWindhawkInstaller -ErrorAction SilentlyContinue|Where-Object{$_.Path -like "$env:TEMP\PebbleShellUpdate-*"});$i++){Start-Sleep -Milliseconds 100}
   for($i=0;$i -lt 50 -and ($h=[W]::Find($q.Id,'PebbleShellSetup')) -eq [IntPtr]::Zero;$i++){Start-Sleep -Milliseconds 100}
   Start-Sleep -Milliseconds 500;$p=$q;Pic "up-started-$l";Close
  }
  return
 }
 if($Pictures){
  foreach($l in 'en','tr'){
   $a=@("--lang=$l",'--test-dpi=144')
   Open ($a+"--test-ini=$src\missing.ini");Pic "windhawk-$l";Close
   Open $a;Pic "ready-$l";Press 101;Start-Sleep -Milliseconds 1300;Pic "working-$l";Press 103;WaitEnd;Close
   Open ($a+$fast);Press 101;Start-Sleep -Milliseconds 150;WaitEnd;Start-Sleep -Milliseconds 700;Pic "done-$l";Close
   Open ($a+$fast);Pic "update-$l";Press 102;Start-Sleep -Milliseconds 300;Pic "remove-$l";Press 101;Start-Sleep -Milliseconds 150;WaitEnd;Close
  }
  return
 }
 Open @('--lang=en');[W]::Shot($h,"$Out\1-new-en.png");Close
 Open @('--lang=tr',"--test-ini=$src\missing.ini");[W]::Shot($h,"$Out\2-nowindhawk-tr.png");Close
 Open @('--lang=en',"--test-ini=$src\windhawk.ini");[W]::Shot($h,"$Out\3-portable-en.png");Close
 Open @('--lang=tr');Press 101;Start-Sleep 2;[W]::Shot($h,"$Out\4-compiling-tr.png");Press 103;WaitEnd;Start-Sleep -Milliseconds 700;[W]::Shot($h,"$Out\5-cancelled-tr.png");Close
 Open @('--lang=en',$fast);Press 101;Start-Sleep -Milliseconds 150;WaitEnd;Start-Sleep -Milliseconds 700;[W]::Shot($h,"$Out\6-done-en.png");"status: "+[W]::Text([W]::GetDlgItem($h,103));Close
 Open @('--lang=tr',$fast);[W]::Shot($h,"$Out\7-update-tr.png");Press 102;Start-Sleep -Milliseconds 300;[W]::Shot($h,"$Out\a-ask-tr.png");Press 103;Start-Sleep -Milliseconds 300;"go back: "+[W]::Text([W]::GetDlgItem($h,101));Close
 # The real state, only looked at: shows the shield for administrator permission.
 $p=Start-Process $exe @('--background','--lang=tr') -PassThru;Start-Sleep -Milliseconds 900;$h=[W]::Find($p.Id,'PebbleShellSetup');[W]::Shot($h,"$Out\c-real-tr.png");Close
 Open @('--lang=tr',$fast,'--test-dpi=144');[W]::Shot($h,"$Out\b-150-tr.png");Close
 Open @('--lang=tr',$fast,'--fail-at=config');Press 101;Start-Sleep -Milliseconds 150;WaitEnd;Start-Sleep -Milliseconds 700;[W]::Shot($h,"$Out\8-failed-tr.png");Close
 Open @('--lang=tr',$fast);Press 102;Start-Sleep -Milliseconds 200;Press 101;Start-Sleep -Milliseconds 150;WaitEnd;Start-Sleep -Milliseconds 700;[W]::Shot($h,"$Out\9-removed-tr.png");Close
}finally{
 if($p -and !$p.HasExited){$p.Kill()}
 Remove-Item HKCU:\Software\PebbleShellSetupTest -Recurse -ErrorAction SilentlyContinue
 Remove-Item $root -Recurse -Force -ErrorAction SilentlyContinue
 if($made){Remove-Item $src -Recurse -Force}
}
$f=@(Get-ChildItem $Out -Filter '*-*.png'|Where-Object Name -notmatch '150');$im=$f|ForEach-Object{[Drawing.Image]::FromFile($_.FullName)}
$w=$im[0].Width;$hh=$im[0].Height;$b=New-Object Drawing.Bitmap ($w*3),($hh*4);$g=[Drawing.Graphics]::FromImage($b)
for($i=0;$i -lt $im.Count;$i++){$g.DrawImage($im[$i],($i%3)*$w,[Math]::Floor($i/3)*$hh,$w,$hh)};$b.Save("$Out\all.png")
