param([int]$Rounds=5,[string]$Out='benchmark.csv')
$ErrorActionPreference='Stop'
if(Test-Path $Out){throw 'Choose a new results filename'}
$exe=(Resolve-Path "$PSScriptRoot/../Veyndir.exe").Path
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
using System.Diagnostics;
using System.Threading;
public static class BenchWindows {
 delegate bool Callback(IntPtr window,IntPtr data);
 [DllImport("user32.dll")] static extern bool EnumWindows(Callback callback, IntPtr data);
 [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr hwnd);
 [DllImport("user32.dll")] static extern int GetWindowThreadProcessId(IntPtr hwnd,out int pid);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr hwnd,StringBuilder b,int cap);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr hwnd,StringBuilder b,int cap);
 [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr hwnd, out Rect r);
 [DllImport("user32.dll")] static extern IntPtr SendMessageTimeout(IntPtr hwnd,uint msg,IntPtr w,IntPtr l,uint flags,uint timeout,out IntPtr res);
 [DllImport("user32.dll")] static extern bool PostMessage(IntPtr hwnd,uint msg, IntPtr w, IntPtr l);
 [DllImport("winmm.dll")] static extern uint timeBeginPeriod(uint period);
 [DllImport("winmm.dll")] static extern uint timeEndPeriod(uint period);
 struct Rect { public int l,t,r,b; }
 public class Result {
   public string Title="",Class="",Status="";
   public double VisibleMS=-1,ReadyMS=-1,PrivateMiB=-1,WorkingSetMiB=-1;
   public int Width,Height;
 }
 static IntPtr Find(int target){
    IntPtr found=IntPtr.Zero;
    EnumWindows((hwnd,_)=>{
        int id;Rect rect;
        GetWindowThreadProcessId(hwnd,out id);
        if(id!=target || !IsWindowVisible(hwnd) || !GetWindowRect(hwnd,out rect) || rect.r-rect.l<300 || rect.b-rect.t<160) return true;
        found=hwnd;return false;
    },IntPtr.Zero);
    return found;
 }
 public static Result Run(ProcessStartInfo start){
   Result r=new Result();
   timeBeginPeriod(1);
   Process p=null;
   try {
      Stopwatch sw=Stopwatch.StartNew();
      p=Process.Start(start);
      IntPtr h=IntPtr.Zero;
      while(sw.ElapsedMilliseconds<9000 && !p.HasExited) {
         h=Find(p.Id);
         if(h!=IntPtr.Zero){
            if(r.VisibleMS<0)r.VisibleMS=Math.Round(sw.Elapsed.TotalMilliseconds,1);
            IntPtr res;
            if(SendMessageTimeout(h,0,IntPtr.Zero,IntPtr.Zero,2,20,out res)!=IntPtr.Zero){
               r.ReadyMS=Math.Round(sw.Elapsed.TotalMilliseconds,1); break;
            }
         }
         Thread.Sleep(3);
      }
      if(r.ReadyMS>=0) Thread.Sleep(1200);
      if(p.HasExited){r.Status="Exited "+p.ExitCode;return r;}
      h=Find(p.Id);
      if(h==IntPtr.Zero){r.Status="No window";return r;}
      p.Refresh();
      r.PrivateMiB=Math.Round(p.PrivateMemorySize64/1048576d,2);
      r.WorkingSetMiB=Math.Round(p.WorkingSet64/1048576d,2);
      StringBuilder text=new StringBuilder(512);
      GetWindowText(h,text,512);r.Title=text.ToString();
      GetClassName(h,text,512);r.Class=text.ToString();
      Rect a;GetWindowRect(h,out a);r.Width=a.r-a.l;r.Height=a.b-a.t;
      r.Status=(r.ReadyMS>=0 && r.Class!="#32770")?"OK":"Check";
      int id;GetWindowThreadProcessId(h,out id);
      if(id==p.Id) PostMessage(h,0x10,IntPtr.Zero,IntPtr.Zero);
      if(!p.WaitForExit(1700))r.Status+=" forced";
      return r;
   } finally {
      if(p!=null){ if(!p.HasExited){p.Kill();p.WaitForExit();} p.Dispose(); }
      timeEndPeriod(1);
   }
 }
}
'@

$rows = foreach($count in 100,2000) {
    $dir = [IO.Directory]::CreateTempSubdirectory("Veyndir-bench-").FullName
    try {
        for ($i=0;$i -lt $count;$i++) { [IO.File]::WriteAllText("$dir/$i.txt","") }
        $info = [Diagnostics.ProcessStartInfo]::new($exe,('"'+$dir+'"'))
        $info.WorkingDirectory = $dir
        $info.UseShellExecute = $false
        $info.Environment['VEYNDIR_NO_WELCOME']='1'
        for ($i=0;$i -le $Rounds;$i++) {
            $r=[BenchWindows]::Run($info)
            if ($r.Status -ne 'OK' -or $r.Class -ne 'VeyndirFiles') {throw "$($r.Status) $($r.Class)"}
            if($i) {
                [pscustomobject]@{Files=$count;Round=$i;VisibleMs=$r.VisibleMS;ReadyMs=$r.ReadyMS;PrivateMiB=$r.PrivateMiB;WorkingSetMiB=$r.WorkingSetMiB}
            }
        }
    } finally {
        for ($i=0;$i -lt $count;$i++) { [IO.File]::Delete("$dir/$i.txt") }
        [IO.Directory]::Delete($dir)
    }
}
$rows | Export-Csv -NoTypeInformation $Out
$rows | Format-Table
