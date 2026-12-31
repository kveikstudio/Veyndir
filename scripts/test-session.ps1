#requires -Version 7.3
param([Parameter(Mandatory)][string]$Exe)
$ErrorActionPreference='Stop'
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class PortProbe {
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

$dir=[IO.Directory]::CreateTempSubdirectory("Veyndir-Session-").FullName
$file=Join-Path $dir Veyndir-Sitzung.dat
foreach($case in 'three','full','short','overflow','explicit'){
    $info=[Diagnostics.ProcessStartInfo]::new((Resolve-Path $Exe).Path)
    $info.UseShellExecute=$false
    $info.Environment['VEYNDIR_NO_WELCOME']='1'
    $info.Environment['USERPROFILE']=$dir
    $info.Environment['VEYNDIR_SESSION_TEST']=$dir
    $n=switch($case){full{32} overflow{33} default{3}}
    $w=[IO.BinaryWriter]::new([IO.File]::Create($file))
    $w.Write(0x3144534c)
    $w.Write([int]$n)
    $w.Write([int]($n-1))
    for($i=0;$i -lt $n;$i++){
        $path=[IO.Directory]::CreateDirectory("$dir\Ä-$i").FullName
        $w.Write($path.Length)
        $w.Write([int]($i%2))
        if($case -ne 'short' -or $i -ne $n-1){$w.Write([Text.Encoding]::Unicode.GetBytes($path))}
    }
    $w.Dispose()
    if($case -eq 'explicit'){$info.ArgumentList.Add($dir)}
    $hash=(Get-FileHash $file).Hash
    $p=[Diagnostics.Process]::Start($info)
    try{
        $main=Wait-ProbeWindow VeyndirFiles
        $tab=[PortProbe]::GetDlgItem($main,10)
        $actual=[PortProbe]::SendMessageW($tab,0x1304,0,0)
        $selected=[PortProbe]::SendMessageW($tab,0x130B,0,0)
        $expect=if($case -in 'three','full'){$n}else{1}
        if($actual -ne $expect -or $selected -ne $expect-1){throw "$case count $actual selected $selected"}
        Send-ProbeMessage $main 16 0
        if(!$p.WaitForExit(5000) -or $p.ExitCode){throw 'close failed'}
        if($case -in 'three','full','explicit' -and (Get-FileHash $file).Hash -ne $hash){throw "$case hash mismatch"}
        "PASS $case $actual $selected"
    }finally{if(!$p.HasExited){$p.Kill()}}
}
