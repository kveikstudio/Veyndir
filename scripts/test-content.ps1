#requires -Version 7.3
param([Parameter(Mandatory)][string]$Exe)
$ErrorActionPreference='Stop'
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class PortProbe {
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowExW(IntPtr parent,IntPtr after,string cls,string title);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern IntPtr SendMessageTimeoutW(IntPtr h,int msg,IntPtr wp,System.Text.StringBuilder text,uint flags,uint timeout,out IntPtr result);
    public static string Read(IntPtr h){
        var s=new System.Text.StringBuilder(4096);
        SendMessageTimeoutW(h,13,(IntPtr)s.Capacity,s,2,3000,out IntPtr result);
        return s.ToString();
    }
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
$info=[Diagnostics.ProcessStartInfo]::new((Resolve-Path $Exe).Path)
$dir=[IO.Directory]::CreateTempSubdirectory("Veyndir-Port-").FullName
$info.UseShellExecute=$false
$info.ArgumentList.Add($dir)
$info.Environment['VEYNDIR_NO_WELCOME']='1'
$info.Environment['USERPROFILE']=$dir
function New-PreviewFile($name,$parts){
    $zip=[IO.Compression.ZipFile]::Open("$dir\$name",'Create')
    try{
        foreach($key in $parts.Keys){
            $writer=[IO.StreamWriter]::new($zip.CreateEntry($key).Open())
            try{$writer.Write($parts[$key])}finally{$writer.Dispose()}
        }
    }finally{$zip.Dispose()}
}
try{
    New-PreviewFile sample.docx @{'word/document.xml'='<document><p><t>Word probe</t><tab/><t>after tab</t><br/><t>after break</t></p></document>'}
    New-PreviewFile sample.pptx @{
        'ppt/slides/slide2.xml'='<slide><p><t>Slide probe</t></p></slide>'
        'ppt/slides/slide1.xml'='<slide><p><t>Second slide</t></p></slide>'
        'ppt/presentation.xml'='<presentation xmlns:r="urn:rels"><sldId r:id="r2"/><sldId r:id="r1"/></presentation>'
        'ppt/_rels/presentation.xml.rels'='<Relationships><Relationship Id="r1" Target="slides/slide1.xml"/><Relationship Id="r2" Target="slides/slide2.xml"/><Relationship Id="rX" TargetMode="External" Target="slides/slide2.xml"/></Relationships>'
        'other/slides/slide3.xml'='<slide><p><t>Wrong part</t></p></slide>'
    }
    New-PreviewFile sample.xlsx @{
        'xl/sharedStrings.xml'='<sst><si><t>First value</t></si><si><r><t>Shared </t></r><r><t>probe</t></r></si><si/><si><t>Last value</t></si></sst>'
        'xl/worksheets/sheet1.xml'='<sheet><row><c r="A1" t="s"><v>1</v></c><c r="B1"><f>2<![CDATA[+]]>3</f></c><c r="C1" t="s"><v>999999</v></c><c r="D1"><f>1+6</f><v>7</v></c><c r="E1" t="s"><v>0</v></c><c r="F1" t="s"><v>3</v></c></row></sheet>'
    }
    $sub=[IO.Directory]::CreateDirectory("$dir\sub folder").FullName
    [IO.File]::WriteAllText("$sub\sample.txt",'find "me"\')
    $token='FolderProbe'+[guid]::NewGuid().ToString('N')
    $leaf=[IO.Directory]::CreateDirectory("$sub\$token").FullName
    [IO.File]::WriteAllText("$dir\$token.txt",'decoy')
    $p=[Diagnostics.Process]::Start($info)
    $main=Wait-ProbeWindow VeyndirFiles
    $filter=[PortProbe]::GetDlgItem($main,13)
    foreach($case in @(@('docx','Word probe'),@('pptx','Slide probe'),@('xlsx','Shared probe'))){
        if(![PortProbe]::SetWindowTextW($filter,'ext:'+$case[0])){throw 'Filter failed'}
        Send-ProbeMessage $filter 256 13
        Send-ProbeMessage $main 32769 51
        $preview=Wait-ProbeWindow VeyndirQuickLook
        for($i=0;$i -lt 50;$i++){
            $text=[PortProbe]::FindWindowExW($preview,0,'Edit',[NullString]::Value)
            if($text -and [PortProbe]::Read($text).Contains($case[1])){break}
            Start-Sleep -Milliseconds 60
        }
        if($i -eq 50){throw "Missing $($case[1])"}
        $shown=[PortProbe]::Read($text)
        if($case[0] -eq 'docx' -and $shown -notmatch "Word probe\tafter tab\r?\nafter break"){throw 'Word spacing'}
        if($case[0] -eq 'pptx' -and ($shown -notmatch '(?s)Slide probe.*Second slide' -or $shown.Contains('Wrong part'))){throw 'Slide order or member selection'}
        if($case[0] -eq 'xlsx'){
            if($shown -notmatch 'E1   First value.*F1   Last value'){throw 'Shared-string indices'}
            if(!$shown.Contains('=2+3')){throw 'Missing split formula'}
            if(!$shown.Contains('[…]')){throw 'Invalid shared-string reference'}
            if($shown.Contains('=1+6') -or !$shown.Contains('D1   7')){throw 'Cached formula result'}
        }
        Send-ProbeMessage $preview 256 27
        "PASS $($case[0])"
    }
    $null=[PortProbe]::SetWindowTextW($filter,'')
    Send-ProbeMessage $main 32769 84
    $search=Wait-ProbeWindow VeyndirTextSearch
    $edit=[PortProbe]::FindWindowExW($search,0,'Edit',[NullString]::Value)
    $list=[PortProbe]::FindWindowExW($search,0,'SysListView32',[NullString]::Value)
    if(![PortProbe]::SetWindowTextW($edit,'find "me"\')){throw 'Search text failed'}
    Send-ProbeMessage $edit 256 13
    for($i=0;$i -lt 100;$i++){
        if([PortProbe]::SendMessageW($list,4100,0,0) -eq 1){break}
        Start-Sleep -Milliseconds 80
    }
    if($i -eq 100){throw 'Expected one nested literal match'}
    Send-ProbeMessage $search 16 0
    'PASS recursive literal search with quotes and trailing backslash'
    # Only the nested directory changes. No explicit navigation or F5.
    $mainList=[PortProbe]::GetDlgItem($main,14)
    $null=[PortProbe]::SetWindowTextW($filter,'>1MiB')
    if([PortProbe]::SendMessageW($mainList,4100,0,0) -ne 0){throw 'Unexpected large entry'}
    $file=[IO.File]::OpenWrite("$leaf\large.dat")
    try{$file.SetLength(2097152)}finally{$file.Dispose()}
    for($i=0;$i -lt 160;$i++){
        if([PortProbe]::SendMessageW($mainList,4100,0,0) -eq 1){break}
        Start-Sleep -Milliseconds 80
    }
    if($i -eq 160){throw 'Missing size update after nested write'}
    [IO.File]::Delete("$leaf\large.dat")
    for($i=0;$i -lt 160;$i++){
        if([PortProbe]::SendMessageW($mainList,4100,0,0) -eq 0){break}
        Start-Sleep -Milliseconds 80
    }
    if($i -eq 160){throw 'Missing size update after nested removal'}
    $null=[PortProbe]::SetWindowTextW($filter,'')
    'PASS background size refresh on nested write and removal'
    Send-ProbeMessage $main 32769 70
    $quick=Wait-ProbeWindow VeyndirQuickPath
    $inputBox=[PortProbe]::GetDlgItem($quick,1)
    if(![PortProbe]::SetWindowTextW($inputBox,$token)){throw 'Quick Path text failed'}
    $hits=[PortProbe]::GetDlgItem($quick,2)
    for($i=0;$i -lt 100;$i++){
        if([PortProbe]::SendMessageW($hits,395,0,0) -eq 1){break}
        Start-Sleep -Milliseconds 60
    }
    if($i -eq 100){throw 'Expected one nested directory and no file'}
    Send-ProbeMessage $inputBox 256 13
    $p.Refresh()
    if(!$p.MainWindowTitle.StartsWith($token+'  ')){throw 'Wrong quick path destination'}
    'PASS recursive Quick Path opens the nested folder and ignores a file'
    Send-ProbeMessage $main 16 0
    if(!$p.WaitForExit(4000) -or $p.ExitCode){throw 'Unclean exit'}
}finally{
    if($p -and !$p.HasExited){$p.Kill();$p.WaitForExit()}
    if($p){$p.Dispose()}
    foreach($name in 'sample.docx','sample.pptx','sample.xlsx','sub folder\sample.txt'){[IO.File]::Delete("$dir\$name")}
    if($token){[IO.File]::Delete("$dir\$token.txt")}
    if($leaf){[IO.File]::Delete("$leaf\large.dat");[IO.Directory]::Delete($leaf)}
    if($sub){[IO.Directory]::Delete($sub)}
    [IO.Directory]::Delete($dir)
}
