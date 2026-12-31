#requires -Version 7.3
# Use a dedicated test folder with mixed media. Saves three screenshots.
# Temporarily adjusts two current-user preferences and restores them in finally.
param(
 [Parameter(Mandatory)][string]$Exe,
 [Parameter(Mandatory)][string]$Folder,
 [Parameter(Mandatory)][string]$Output
)
$ErrorActionPreference='Stop'
if(!(Test-Path -LiteralPath $Exe -PathType Leaf) -or !(Test-Path -LiteralPath $Folder -PathType Container)){throw 'Invalid executable or test folder'}
if($Output -match '[\\/:*?"<>|]'){throw 'Output should be a filename prefix'}
$destination=Join-Path $PSScriptRoot '../.build/Veyndir'
$null=New-Item $destination -ItemType Directory -Force
Add-Type -AssemblyName System.Drawing
if(!('VeyndirThumbCheck' -as [type])){
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class VeyndirThumbCheck {
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hwnd,IntPtr dc,int flags);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr hwnd, [Out] int[] rect);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr hwnd, [In, Out] int[] point);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr hwnd,int id);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr hwnd,int msg,IntPtr w,IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr hwnd,int msg,IntPtr w,IntPtr l);
}
'@
}
function Send-DemoPost($handle,[int]$msg,[int]$w,[int]$l){
 if(![VeyndirThumbCheck]::PostMessageW($handle,$msg,$w,$l)){throw "PostMessage $msg failed"}
}
function Invoke-DemoCmd([int]$id){
 Send-DemoPost $win 32769 $id 0
 Start-Sleep -Milliseconds 300
}
function Get-DemoSpacing {
 [VeyndirThumbCheck]::SendMessageW($list,0x1033,0,0).ToInt32() -shr 16
}
function Confirm-DemoView([int]$view){
 if([VeyndirThumbCheck]::SendMessageW($list,0x108f,0,0).ToInt32() -ne $view){throw "Unexpected list view, expected $view"}
}
function Save-DemoFrame($name){
 Start-Sleep -Seconds 2
 $p.Refresh()
 if($p.HasExited){throw "Exited during $name"}
 $rect=[int[]]::new(4)
 if(![VeyndirThumbCheck]::GetClientRect($win,$rect)){throw 'No client rect'}
 $bmp=[Drawing.Bitmap]::new($rect[2],$rect[3])
 try{
  $g=[Drawing.Graphics]::FromImage($bmp)
  try{
   $dc=$g.GetHdc()
   try{if(![VeyndirThumbCheck]::PrintWindow($win,$dc,3)){throw "PrintWindow failed for $name"}}
   finally{$g.ReleaseHdc($dc)}
  }finally{$g.Dispose()}
  $file=Join-Path $destination "$Output$name.png"
  $bmp.Save($file,[Drawing.Imaging.ImageFormat]::Png)
  [pscustomobject]@{Frame=$file;WorkingSetMiB=[Math]::Round($p.WorkingSet64/1MB,2);PrivateMiB=[Math]::Round($p.PrivateMemorySize64/1MB,2);Zoom=$key.GetValue('ThumbnailZoom')}
 }finally{$bmp.Dispose()}
}

$info=[Diagnostics.ProcessStartInfo]::new((Get-Item -LiteralPath $Exe).FullName,('"'+(Get-Item -LiteralPath $Folder).FullName.TrimEnd('\')+'"'))
$info.UseShellExecute=$false
$info.EnvironmentVariables['VEYNDIR_NO_WELCOME']='1'
$p=$null
$win=[IntPtr]::Zero
$keyPath='Software\Veyndir'
$key=[Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($keyPath,$true)
$created=$null -eq $key
if($created){$key=[Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($keyPath)}
$before=@{}
try{
 foreach($name in 'ThumbnailOptions','ThumbnailZoom'){
  $value=$key.GetValue($name,$null,[Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
  if($null -eq $value){$before[$name]=$null}
  else{$before[$name]=@{Value=$value;Kind=$key.GetValueKind($name)}}
 }
 $key.SetValue('ThumbnailOptions',126,[Microsoft.Win32.RegistryValueKind]::DWord)
 $key.SetValue('ThumbnailZoom',100,[Microsoft.Win32.RegistryValueKind]::DWord)
 $p=[Diagnostics.Process]::Start($info)
 for($i=0;$i -lt 100;$i++){
  $p.Refresh()
  if($p.HasExited){throw 'Veyndir exited on startup'}
  $win=$p.MainWindowHandle
  $list=[VeyndirThumbCheck]::GetDlgItem($win,14)
  if($list -ne [IntPtr]::Zero){break}
  Start-Sleep -Milliseconds 100
 }
 if($list -eq [IntPtr]::Zero){throw 'Missing list control'}
 Invoke-DemoCmd 250
 Save-DemoFrame Detail
 Confirm-DemoView 1
 if($key.GetValue('ThumbnailOptions') -ne 127){throw 'Details thumbnails not enabled'}
 if([VeyndirThumbCheck]::SendMessageW($list,0x1004,0,0).ToInt32() -lt 15){throw 'Expected at least 15 test items'}
 $clock=[Diagnostics.Stopwatch]::StartNew()
 Send-DemoPost $win 32769 50 0
 while([VeyndirThumbCheck]::SendMessageW($list,0x108f,0,0).ToInt32() -ne 0){
    if($clock.ElapsedMilliseconds -gt 3000){throw 'Gallery timeout'}
    [Threading.Thread]::Sleep(1)
 }
 "Gallery view change ms $($clock.Elapsed.TotalMilliseconds)"
 $peaks=@{}
 while($clock.ElapsedMilliseconds -lt 5500){
   foreach($child in [Diagnostics.Process]::GetProcessesByName('Veyndir')){
    try{
      if($child.Id -ne $p.Id -and $child.Path -eq $info.FileName){
       $peaks[$child.Id]=[Math]::Max([long]$peaks[$child.Id],$child.PrivateMemorySize64)
      }
    }catch [InvalidOperationException]{}finally{$child.Dispose()}
   }
   [Threading.Thread]::Sleep(5)
 }
 foreach($v in $peaks.Values){"Helper sampled private MiB $([math]::Round($v/1MB,2))"}
 Save-DemoFrame Gallery
 Confirm-DemoView 0
 $initial=Get-DemoSpacing
 $rect=[int[]]::new(4)
 if(![VeyndirThumbCheck]::GetClientRect($list,$rect)){throw 'No list rect'}
 $point=[int[]]@(($rect[2] -shr 1),($rect[3] -shr 1))
 if(![VeyndirThumbCheck]::ClientToScreen($list,$point)){throw 'No list center'}
 $clock.Restart()
 Send-DemoPost $list 0x020A ((480 -shl 16) -bor 8) (($point[1] -shl 16) -bor ($point[0] -band 65535))
 while((Get-DemoSpacing) -le $initial){
    if($clock.ElapsedMilliseconds -gt 3000){throw 'Zoom timeout'}
    [Threading.Thread]::Sleep(1)
 }
 "Zoom spacing change ms $($clock.Elapsed.TotalMilliseconds)"
 Save-DemoFrame Zoom
 $clock.Restart()
 $null=[VeyndirThumbCheck]::SendMessageW($list,4115,14,0)
 "Scroll to item 15 request ms $($clock.Elapsed.TotalMilliseconds)"
 if((Get-DemoSpacing) -le $initial -or $key.GetValue('ThumbnailZoom') -le 100){throw 'Gallery zoom did not increase'}
 Invoke-DemoCmd 256
 if((Get-DemoSpacing) -ne $initial -or $key.GetValue('ThumbnailZoom') -ne 100){throw 'Gallery zoom did not reset'}
 Invoke-DemoCmd 50
 Confirm-DemoView 1
 'PASS details, gallery, Ctrl+wheel, reset, details'
}finally{
 try{
  if($p -and !$p.HasExited){
   if($win -ne [IntPtr]::Zero){$null=[VeyndirThumbCheck]::PostMessageW($win,16,0,0)}
   if(!$p.WaitForExit(3000)){$p.Kill();$p.WaitForExit()}
  }
 }finally{
  try{
   foreach($name in $before.Keys){
    $saved=$before[$name]
    if($null -eq $saved){$key.DeleteValue($name,$false)}
    else{$key.SetValue($name,$saved.Value,$saved.Kind)}
   }
   $delete=$created -and $key.ValueCount -eq 0 -and $key.SubKeyCount -eq 0
  }finally{$key.Dispose()}
  if($delete){[Microsoft.Win32.Registry]::CurrentUser.DeleteSubKey($keyPath,$false)}
  if($p){$p.Dispose()}
 }
}
