#requires -Version 7.3
param([Parameter(Mandatory)][string]$Exe)
$ErrorActionPreference='Stop'
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class PortProbe {
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr window,IntPtr dc,int flags);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr window,[Out] int[] bounds);
    delegate bool Callback(IntPtr window,IntPtr data);
    [DllImport("user32.dll")] static extern bool EnumWindows(Callback callback,IntPtr data);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr window,out int id);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassNameW(IntPtr window,System.Text.StringBuilder text,int n);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h,int id);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h,int msg,int w,int l);
    [DllImport("user32.dll")] public static extern int SendMessageW(IntPtr h,int msg,int w,int l);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern IntPtr SendMessageTimeoutW(IntPtr h,int msg,IntPtr wp,string text,uint flags,uint timeout,out IntPtr result);
    public static bool SetWindowTextW(IntPtr h,string text) {
        return SendMessageTimeoutW(h,12,IntPtr.Zero,text,2,5000,out IntPtr result)!=IntPtr.Zero && result!=IntPtr.Zero;
    }
    public static IntPtr Find(int process,string name) {
        IntPtr found=IntPtr.Zero;
        EnumWindows((h,_)=>{
            int id;GetWindowThreadProcessId(h,out id);
            if(id!=process)return true;
            var text=new System.Text.StringBuilder(100);
            GetClassNameW(h,text,100);
            if(text.ToString()!=name)return true;
            found=h;return false;
        },IntPtr.Zero);
        return found;
    }
}
'@
function Wait-ProbeWindow($name){
    for($i=0;$i -lt 100;$i++){
        if($p.HasExited){throw "Process exited while waiting for $name"}
        $h=[PortProbe]::Find($p.Id,$name)
        if($h -ne 0){Start-Sleep -Milliseconds 250;return $h}
        Start-Sleep -Milliseconds 60
    }
    throw "Timeout waiting for $name"
}
function Send-ProbeMessage($h,$msg,$w){
    if(![PortProbe]::PostMessageW($h,$msg,$w,0)){throw "Post failed $msg"}
    Start-Sleep -Milliseconds 180
}
function Confirm-Count($h,$id,$n){
    $view=[PortProbe]::GetDlgItem($h,$id)
    for($i=0;$i -lt 50;$i++){
        $actual=[PortProbe]::SendMessageW($view,4100,0,0)
        if($actual -eq $n){return}
        Start-Sleep -Milliseconds 40
    }
    if($actual -ne $n){throw "Expected $n items in $id, got $actual"}
}
$info=[Diagnostics.ProcessStartInfo]::new((Resolve-Path $Exe).Path)
$dir=[IO.Directory]::CreateTempSubdirectory("Veyndir-Port-").FullName
$info.UseShellExecute=$false
$info.ArgumentList.Add($dir)
$info.Environment['VEYNDIR_NO_WELCOME']='1'
$info.Environment['USERPROFILE']=$dir
$info.Environment['VEYNDIR_SAMPLE']='PortSample1'
$info.WorkingDirectory=[IO.Path]::GetDirectoryName($dir)
try{
    foreach($name in 'a.txt','b.txt','c.log'){[IO.File]::WriteAllText("$dir\$name",'demo')}
    [IO.File]::AppendAllText("$dir\b.txt","a`nb`n")
    [IO.File]::AppendAllText("$dir\c.log",'demodemo')
    $null=[IO.Directory]::CreateDirectory("$dir\PortSample1")
    $null=[IO.Directory]::CreateDirectory("$dir\PortSample2")
    $null=[IO.Directory]::CreateDirectory("$dir\PortSample10")
    $p=[Diagnostics.Process]::Start($info)
    $main=Wait-ProbeWindow VeyndirFiles
    $filter=[PortProbe]::GetDlgItem($main,13)
    $list=[PortProbe]::GetDlgItem($main,14)
    foreach($case in @(@(':folders',3),@(':Dateien',3),@('ext:TXT',2),@('re:^[ab]\.txt$',2),@('>1B',3),@('',6))){
        if(![PortProbe]::SetWindowTextW($filter,$case[0])){throw 'Filter edit failed'}
        Confirm-Count $main 14 $case[1]
    }
    'PASS filters and reset'
    Send-ProbeMessage $main 32769 210
    $dups=Wait-ProbeWindow VeyndirDuplicates
    $start=[PortProbe]::GetDlgItem($dups,1)
    if($start -eq [IntPtr]::Zero){throw 'Missing duplicate scan button'}
    Send-ProbeMessage $start 256 9
    Send-ProbeMessage $dups 256 27
    if([PortProbe]::Find($p.Id,'VeyndirDuplicates') -ne [IntPtr]::Zero){throw 'Duplicate search Escape failed'}
    'PASS duplicate search, Tab and Escape'
    # The third file is largest. Pressing Down chooses the second-largest
    # file in the treemap, which is b.txt at index 4 in the sorted view.
    Send-ProbeMessage $list 256 118 # F7 through the message pump
    $chart=Wait-ProbeWindow VeyndirUsage
    Send-ProbeMessage $chart 256 40
    Send-ProbeMessage $chart 256 13
    $selected=[PortProbe]::SendMessageW($list,0x100C,-1,2)
    if($selected -ne 4){throw "Unexpected treemap selection $selected"}
    'PASS treemap ranking and navigation'
    if(![PortProbe]::PostMessageW($list,256,32,0x40000001)){throw 'Cannot post repeated Space'}
    Start-Sleep -Milliseconds 180
    if([PortProbe]::Find($p.Id,'VeyndirQuickLook') -ne [IntPtr]::Zero){throw 'Repeated Space opened a preview'}
    Send-ProbeMessage $list 256 32
    $preview=Wait-ProbeWindow VeyndirQuickLook
    for($i=0;$i -lt 50;$i++){
        $text=[PortProbe]::GetDlgItem($preview,0)
        if($text -and [PortProbe]::SendMessageW($text,14,0,0) -eq 10){break}
        Start-Sleep -Milliseconds 50
    }
    if($i -eq 50 -or [PortProbe]::SendMessageW($text,186,0,0) -ne 3){throw 'Preview line normalization failed'}
    Send-ProbeMessage $preview 256 27
    'PASS text preview, line endings and Escape'
    Send-ProbeMessage $main 32769 70
    $quick=Wait-ProbeWindow VeyndirQuickPath
    $null=[PortProbe]::SetWindowTextW([PortProbe]::GetDlgItem($quick,1),'PortSample')
    $hits=[PortProbe]::GetDlgItem($quick,2)
    for($i=0;$i -lt 60 -and [PortProbe]::SendMessageW($hits,395,0,0) -lt 1;$i++){Start-Sleep -Milliseconds 80}
    if([PortProbe]::SendMessageW($hits,395,0,0) -lt 1){throw 'Quick path missing'}
    Send-ProbeMessage $quick 16 0
    'PASS quick path'
    $null=[PortProbe]::SetWindowTextW($filter,'ext:txt')
    Confirm-Count $main 14 2
    Send-ProbeMessage $filter 256 13
    if([PortProbe]::SendMessageW($list,0x1032,0,0) -ne 1){throw 'Expected one selected file before staging'}
    Send-ProbeMessage $main 32769 71
    Send-ProbeMessage $main 32769 71
    Send-ProbeMessage $main 32769 72
    $shelf=Wait-ProbeWindow VeyndirShelf
    Confirm-Count $shelf 390 1
    Send-ProbeMessage $shelf 256 27
    if([PortProbe]::Find($p.Id,'VeyndirShelf') -ne [IntPtr]::Zero){throw 'Shelf Escape failed'}
    'PASS keyboard selection and deduplicated shelf'
    Send-ProbeMessage $main 32769 83
    $rename=Wait-ProbeWindow VeyndirBatchRename
    $null=[PortProbe]::SetWindowTextW([PortProbe]::GetDlgItem($rename,12),'{name}-{n:03}')
    Confirm-Count $rename 13 1
    Send-ProbeMessage $rename 256 27
    if([PortProbe]::Find($p.Id,'VeyndirBatchRename') -ne [IntPtr]::Zero){throw 'Rename Escape failed'}
    'PASS rename preview and cancel'
    # Natural numeric order differs from lexical order. Open the first folder
    # in a new tab in both directions. Command 22 never opens a file.
    foreach($expected in 'PortSample10','PortSample1'){
        Send-ProbeMessage $main 32769 40
        $null=[PortProbe]::SetWindowTextW($filter,'PortSample')
        Confirm-Count $main 14 3
        Send-ProbeMessage $filter 256 13
        Send-ProbeMessage $main 32769 22
        $p.Refresh()
        if(!$p.MainWindowTitle.StartsWith($expected+'  ')){throw "Unexpected order for $expected"}
        Send-ProbeMessage $main 32769 21
        Confirm-Count $main 14 6

    }
    'PASS numeric sort and reverse order'
    foreach($count in 7,8){
        Send-ProbeMessage $main 32769 30
        Confirm-Count $main 14 $count
        $edit=[PortProbe]::SendMessageW($list,0x1018,0,0)
        if(!$edit){throw 'Missing new folder edit'}
        Send-ProbeMessage ([IntPtr]$edit) 256 27
    }
    if([IO.Directory]::GetDirectories($dir).Length -ne 5){throw 'Missing folder after name collision'}
    'PASS create folder and retry name collision'
    $address=[PortProbe]::GetDlgItem($main,12)
    foreach($path in 'PortSample1','"%VEYNDIR_SAMPLE%"',('"' + $dir + '\PortSample10\"')){
        if(![PortProbe]::SetWindowTextW($address,$path)){throw 'Address edit failed'}
        Send-ProbeMessage $address 256 13
        Confirm-Count $main 14 0
        Send-ProbeMessage $list 0x020C 0x10000 # XBUTTON1 back
        Confirm-Count $main 14 8
        Send-ProbeMessage $list 0x020C 0x20000 # XBUTTON2 forward
        Confirm-Count $main 14 0
        Send-ProbeMessage $main 32769 3
        Confirm-Count $main 14 8
    }
    'PASS relative paths, environment expansion, quotes and parent, mouse back and forward'
    # Exercise the actual tab control, including restoring a closed tab.
    $tabs=[PortProbe]::GetDlgItem($main,10)
    foreach($command in 20,21,26,21){
        Send-ProbeMessage $main 32769 $command
        $expected=if($command -eq 21){1}else{2}
        if([PortProbe]::SendMessageW($tabs,0x1304,0,0) -ne $expected){throw "Tab count after $command"}
        if([PortProbe]::SendMessageW($tabs,0x130b,0,0) -ne ($expected-1)){throw "Active tab after $command"}
    }
    'PASS create, close, reopen and select native tabs'

    # Decode a real JPEG through the preview worker. Check the center of the
    # rendered client area so a working window with a broken decoder fails.
    Add-Type -AssemblyName System.Drawing
    $jpg=Join-Path $dir 'PortSample1\Preview.jpg'
    $sample=[Drawing.Bitmap]::new(240,180)
    try{
        $g=[Drawing.Graphics]::FromImage($sample)
        try{$g.Clear([Drawing.Color]::FromArgb(242,20,35))}finally{$g.Dispose()}
        $sample.Save($jpg,[Drawing.Imaging.ImageFormat]::Jpeg)
    }finally{$sample.Dispose()}
    if(![PortProbe]::SetWindowTextW($address,(Split-Path $jpg))){throw 'Address edit failed'}
    Send-ProbeMessage $address 256 13
    Confirm-Count $main 14 1
    Send-ProbeMessage $list 256 36
    Send-ProbeMessage $list 256 32
    $preview=Wait-ProbeWindow VeyndirQuickLook
    $bounds=[int[]]::new(4)
    if(![PortProbe]::GetClientRect($preview,$bounds)){throw 'Missing preview bounds'}
    $frame=[Drawing.Bitmap]::new($bounds[2],$bounds[3])
    $decoded=$false
    try{
        for($attempt=0;$attempt -lt 30;$attempt++){
            $g=[Drawing.Graphics]::FromImage($frame)
            try{
                $dc=$g.GetHdc()
                try{if(![PortProbe]::PrintWindow($preview,$dc,3)){throw 'Cannot render preview'}}
                finally{$g.ReleaseHdc($dc)}
            }finally{$g.Dispose()}
            $color=$frame.GetPixel([int]($frame.Width/2),[int]($frame.Height/2))
            if($color.R -gt 220 -and $color.G -lt 45 -and $color.B -lt 60){$decoded=$true;break}
            Start-Sleep -Milliseconds 100
        }
    }finally{$frame.Dispose()}
    if(!$decoded){throw "Wrong JPEG preview color $color"}
    Send-ProbeMessage $preview 256 27
    if([PortProbe]::Find($p.Id,"VeyndirQuickLook") -ne [IntPtr]::Zero){throw "JPEG preview Escape failed"}
    'PASS JPEG preview pixel and Escape'

    Send-ProbeMessage $main 16 0
    if(!$p.WaitForExit(4000) -or $p.ExitCode){throw 'Unclean exit'}
}finally{
    if($p -and !$p.HasExited){$p.Kill();$p.WaitForExit()}
    if($p){$p.Dispose()}
    foreach($name in 'a.txt','b.txt','c.log'){[IO.File]::Delete("$dir\$name")}
    [IO.File]::Delete("$dir\PortSample1\Preview.jpg")
    [IO.Directory]::Delete("$dir\PortSample1")
    [IO.Directory]::Delete("$dir\PortSample2")
    [IO.Directory]::Delete("$dir\PortSample10")
    foreach($folder in [IO.Directory]::GetDirectories($dir)){[IO.Directory]::Delete($folder)}
    [IO.Directory]::Delete($dir)
}
