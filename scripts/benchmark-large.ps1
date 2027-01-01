#requires -Version 7.3
# Interactive Windows desktop. Pass zero warms both builds. A complete list
# means LVM_GETITEMCOUNT has returned 20,000, independent of screen painting.
param(
    [Parameter(Mandatory)][string]$Veyndir,
    [Parameter(Mandatory)][string]$Baseline,
    [ValidateRange(1,1000)][int]$Rounds=5,
    [string]$Out='large.csv'
)
$ErrorActionPreference='Stop'
if(Test-Path -LiteralPath $Out){throw 'Choose a new results filename'}
$bins=@{
    Veyndir=(Resolve-Path -LiteralPath $Veyndir).Path
    Baseline=(Resolve-Path -LiteralPath $Baseline).Path
}
if(!('LargeFolderProbe' -as [type])){
Add-Type @'
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;

public static class LargeFolderProbe {
    [DllImport("kernel32.dll")] static extern bool QueryProcessCycleTime(IntPtr process,out ulong cycles);
    [DllImport("user32.dll")] static extern IntPtr GetDlgItem(IntPtr hwnd,int id);
    [DllImport("user32.dll",CharSet=CharSet.Unicode,ExactSpelling=true)]
    static extern IntPtr SendMessageTimeoutW(IntPtr hwnd,int msg,IntPtr wp,string lp,
        uint flags,uint timeout,out IntPtr result);

    // LVM_GETITEMCOUNT takes no pointers. WM_SETTEXT is marshalled by Windows.
    static int Message(IntPtr hwnd,int message,string value=null){
        if(SendMessageTimeoutW(hwnd,message,IntPtr.Zero,value,2,15000,out IntPtr result)==IntPtr.Zero)
            throw new TimeoutException("Timed out or failed sending message "+message);
        return result.ToInt32();
    }
    static void CheckRows(IntPtr list,int expected){
        int actual=Message(list,0x1004);
        if(actual!=expected)throw new Exception("Expected "+expected+" rows, got "+actual);
    }
    static double Filter(IntPtr edit,IntPtr list,string value,int expected){
        var watch=Stopwatch.StartNew();
        if(Message(edit,0x000c,value)==0)throw new Exception("Cannot set filter");
        // EN_CHANGE in the edit control rebuilds the list synchronously.
        CheckRows(list,expected);
        return Math.Round(watch.Elapsed.TotalMilliseconds,2);
    }

    public static double[] Run(string exe,string folder){
        var info=new ProcessStartInfo(exe){UseShellExecute=false,WorkingDirectory=folder};
        info.ArgumentList.Add(folder);
        info.Environment["VEYNDIR_NO_WELCOME"]="1";
        var watch=Stopwatch.StartNew();
        using(var p=Process.Start(info)){
            try{
                IntPtr list=IntPtr.Zero,edit=IntPtr.Zero;
                for(;;){
                    if(p.HasExited)throw new Exception("Process exited during startup");
                    if(watch.ElapsedMilliseconds>=30000)throw new TimeoutException("Incomplete listing");
                    if(list==IntPtr.Zero || edit==IntPtr.Zero){
                        p.Refresh();
                        IntPtr h=p.MainWindowHandle;
                        if(h!=IntPtr.Zero){
                            list=GetDlgItem(h,14);
                            edit=GetDlgItem(h,13);
                        }
                    }
                    if(list!=IntPtr.Zero && edit!=IntPtr.Zero && Message(list,0x1004)==20000)break;
                    Thread.Sleep(3);
                }
                double listed=Math.Round(watch.Elapsed.TotalMilliseconds,2);
                if(!QueryProcessCycleTime(p.Handle,out ulong cycles))throw new Exception("Cannot read listing cycle count");
                Thread.Sleep(1200);
                p.Refresh();
                double memory=Math.Round(p.PrivateMemorySize64/1048576d,3);
                double resident=Math.Round(p.WorkingSet64/1048576d,3);
                CheckRows(list,20000);
                // Sample-00000 through Sample-19999. The third digit is fixed
                // and the first must be 1, leaving 1,000 matches.
                double filtered=Filter(edit,list,@"re:^Sample-1[0-9]7[0-9][0-9]\.txt$",1000);
                double reset=Filter(edit,list,"",20000);
                return new[]{listed,memory,resident,filtered,reset,(double)cycles};
            }finally{
                if(!p.HasExited){
                    p.CloseMainWindow();
                    if(!p.WaitForExit(3500) && !p.HasExited){
                        p.Kill();
                        p.WaitForExit();
                        throw new Exception("Benchmark process did not close normally");
                    }
                }
            }
        }
    }
}
'@
}
$dir=[IO.Directory]::CreateTempSubdirectory("Veyndir-Large-").FullName
$created=0
try{
    for($i=0;$i -lt 20000;$i++){
        $path=Join-Path $dir ('Sample-{0:D5}.txt' -f $i)
        [IO.File]::Open($path,[IO.FileMode]::CreateNew).Dispose()
        $created++
    }
    for($pass=0;$pass -le $Rounds;$pass++){
        $order=if($pass%2){'Baseline','Veyndir'}else{'Veyndir','Baseline'}
        foreach($app in $order){
            $r=[LargeFolderProbe]::Run($bins[$app],$dir)
            $row=[pscustomobject]@{
                App=$app
                Items=20000
                Pass=$pass
                ListedMs=$r[0]
                PrivateMiB=$r[1]
                WorkingSetMiB=$r[2]
                FilterMs=$r[3]
                Matches=1000
                ResetMs=$r[4]
                ListedCycles=[uint64]$r[5]
            }
            $row | Export-Csv -NoTypeInformation -LiteralPath $Out -Append
            $row
            Start-Sleep -Milliseconds 180
        }
    }
}finally{
    for($i=0;$i -lt $created;$i++){
        [IO.File]::Delete((Join-Path $dir ('Sample-{0:D5}.txt' -f $i)))
    }
    [IO.Directory]::Delete($dir)
}
