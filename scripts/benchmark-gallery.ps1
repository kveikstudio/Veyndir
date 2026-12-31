#requires -Version 7.3
param([Parameter(Mandatory)][string]$Veyndir,[string]$Out='gallery.csv',[int]$Rounds=3,[ValidateRange(1,100)][int]$Cycles=1)
$ErrorActionPreference='Stop'
if(Test-Path $Out){throw 'Choose a new results filename'}
$exe=(Resolve-Path -LiteralPath $Veyndir).Path
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class GalleryProbe {
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h,int id);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h,int msg,int w,int l);
    [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h,int msg,int w,int l);
}
'@
function Measure-GalleryStage([string]$Stage,[int]$View){
    $current=[GalleryProbe]::SendMessageW($list,4239,0,0).ToInt32()
    if($current -ne $View){throw "Wrong list view for $Stage ($current)"}
    $p.Refresh()
    $item=[pscustomobject]@{
        Run=$run
        Stage=$Stage
        PrivateMiB=[Math]::Round($p.PrivateMemorySize64/1MB,2)
        WorkingSetMiB=[Math]::Round($p.WorkingSet64/1MB,2)
    }
    if($Cycles -gt 1){$item|Add-Member -NotePropertyName Cycle -NotePropertyValue $cycle}
    $item
}
$folder=[IO.Directory]::CreateTempSubdirectory("Veyndir-Gallery-").FullName
try{
$r=[Random]::new(77)
for($i=1;$i -le 144;$i++){
  $bmp=[Drawing.Bitmap]::new(960,640)
  $g=[Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode='AntiAlias'
  $pal=@('175e78 ffcba2 103957','ae484e ffc065 39214a','2e4468 ff9c71 191c41','299997 f9e8af 103943','5154a0 ef9ba5 16234a','226a94 97e8df 123952')[$r.Next(6)].Split(' ')
  $a,$b,$c=$pal|ForEach-Object {[Drawing.ColorTranslator]::FromHtml("#$_")}
  $br=[Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Rectangle]::new(0,0,960,640),$a,$b,[single]90)
  $g.FillRectangle($br,0,0,960,640)
  $g.FillEllipse([Drawing.Brushes]::LemonChiffon,$r.Next(100,725),$r.Next(66,230),126,126)
  for($j=0;$j -lt 4;$j++){
    $brush=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb((90+$j*55),$c))
    $pts=@([Drawing.Point]::new(0,640))
    foreach($x in 0..8){$pts+=[Drawing.Point]::new(($x*120),($r.Next(130,358)+80*$j))}
    $pts+=[Drawing.Point]::new(960,640)
    $g.FillPolygon($brush,[Drawing.Point[]]$pts)
    $brush.Dispose()
  }
  $bmp.Save(("$folder\Sample-{0:D3}.jpg" -f $i),[Drawing.Imaging.ImageFormat]::Jpeg)
  $g.Dispose();$bmp.Dispose();$br.Dispose()
}
$data=foreach($run in 1..$Rounds){
    $info=[Diagnostics.ProcessStartInfo]::new($exe)
    $info.UseShellExecute=$false
    $info.ArgumentList.Add($folder)
    $info.WorkingDirectory=$folder
    $info.Environment['VEYNDIR_NO_WELCOME']='1'
    $p=[Diagnostics.Process]::Start($info)
    try{
        $h=[IntPtr]::Zero
        for($step=0;$step -lt 100;$step++){
            Start-Sleep -Milliseconds 80
            $p.Refresh()
            $h=$p.MainWindowHandle
            if($h -ne [IntPtr]::Zero){break}
        }
        if($h -eq [IntPtr]::Zero){throw 'No visible main window'}
        $list=[GalleryProbe]::GetDlgItem($h,14)
        Start-Sleep -Milliseconds 1500
        if([GalleryProbe]::SendMessageW($list,4100,0,0).ToInt32() -ne 144){throw 'Missing rows'}
        for($cycle=1;$cycle -le $Cycles;$cycle++){
            if($cycle -gt 1){$null=[GalleryProbe]::SendMessageW($list,4115,0,0)}
            Measure-GalleryStage Details 1
            $null=[GalleryProbe]::PostMessageW($h,32769,50,0)
            Start-Sleep -Milliseconds 1600
            Measure-GalleryStage FirstPage 0
            for($row=9;$row -lt 153;$row+=9){
                $null=[GalleryProbe]::SendMessageW($list,4115,[Math]::Min(143,$row),0)
                Start-Sleep -Milliseconds 260
            }
            Start-Sleep -Milliseconds 1200
            Measure-GalleryStage Scrolled 0
            $null=[GalleryProbe]::PostMessageW($h,32769,50,0)
            Start-Sleep -Milliseconds 5400
            Measure-GalleryStage BackToDetails 1
        }
    }finally{
        if(!$p.HasExited){$null=$p.CloseMainWindow();$null=$p.WaitForExit(3500)}
        $p.Dispose()
    }
}
$data | Export-Csv -NoTypeInformation $Out
$data | Format-Table
}finally{
    for($i=1;$i -le 144;$i++){[IO.File]::Delete(("$folder\Sample-{0:D3}.jpg" -f $i))}
    [IO.Directory]::Delete($folder)
}
