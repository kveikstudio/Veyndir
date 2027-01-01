#requires -Version 7.3
param([string]$Veyndir,[string]$BloodExplorer,[string]$Opah,[string]$VeinExplorer,[string]$Baseline,[switch]$StartupOnly,[switch]$PairOnly,[switch]$ShellOnly,[switch]$ExplorerOnly,[int]$Rounds=5,[string]$Out='comparison.csv')
$ErrorActionPreference='Stop'
if($StartupOnly -and (!$PairOnly -or $ShellOnly)){throw 'StartupOnly requires PairOnly'}
$bins=[ordered]@{Veyndir=$Veyndir;BloodExplorer=$BloodExplorer;Opah=$Opah;VeinExplorer=$VeinExplorer;Windows="$env:windir\explorer.exe"}
if($ExplorerOnly){
    if($PairOnly -or $ShellOnly -or $Baseline -or $StartupOnly){throw "Use ExplorerOnly with Veyndir, Rounds and Out"}
    $bins=[ordered]@{Veyndir=$Veyndir;Windows="$env:windir\explorer.exe";Shell="$env:windir\explorer.exe"}
}
if($PairOnly){
    if(!$Baseline){throw 'PairOnly requires Baseline'}
    $bins=[ordered]@{Veyndir=$Veyndir}
}
if($Baseline){$bins['Baseline']=$Baseline}
if($ShellOnly){$bins=[ordered]@{Windows="$env:windir\explorer.exe"}}
foreach($entry in $bins.GetEnumerator()){
    if(!$entry.Value -or !(Test-Path -LiteralPath $entry.Value -PathType Leaf)){throw "Provide a valid executable for $($entry.Key)"}
}
if(Test-Path $Out){throw 'Choose a new results filename'}
$root=[IO.Directory]::CreateTempSubdirectory("FileBench-").FullName
$folders=foreach($n in 100,2000){
    $folder=[IO.Directory]::CreateDirectory("$root\Sample-$n").FullName
    for($i=0;$i -lt $n;$i++){[IO.File]::WriteAllText("$folder\$i.txt",'')}
    $folder
}
$sh=New-Object -ComObject Shell.Application
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
using System.Diagnostics;
using System.Threading;
public static class BenchWindows {
 public static bool StartupOnly;
 [DllImport("kernel32.dll")] static extern bool QueryProcessCycleTime(IntPtr process,out ulong cycles);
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
   public ulong ReadyCycles;
   public double CpuMs;
   public string Title="",Class="",Status="";
   public double VisibleMS=-1,ReadyMS=-1,PrivateMiB=-1,WorkingSetMiB=-1;
   public int Width,Height;
 public long Hwnd;
 public int Pid;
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
 static System.Collections.Generic.HashSet<IntPtr> Cabinets(){
   var list=new System.Collections.Generic.HashSet<IntPtr>();
   EnumWindows((h,_)=>{
      var b=new StringBuilder(100);GetClassName(h,b,100);
      if(b.ToString()=="CabinetWClass")list.Add(h);
      return true;
   },IntPtr.Zero);return list;
 }
 public static Result Explorer(ProcessStartInfo start,Action open){
   var before=Cabinets();var r=new Result();r.Status="Missing";
   var mem=new System.Collections.Generic.Dictionary<int,long[]>();
   foreach(var proc in Process.GetProcessesByName("explorer")){
       using(proc) mem[proc.Id]=new long[]{proc.PrivateMemorySize64,proc.WorkingSet64,proc.TotalProcessorTime.Ticks};
   }
   timeBeginPeriod(1);
   try {
      Stopwatch sw=Stopwatch.StartNew();
      if(open!=null)open();
      using(var launcher=open==null?Process.Start(start):null){
        while(sw.ElapsedMilliseconds<9000){
          foreach(var h in Cabinets()){
            Rect rect;
            if(before.Contains(h)||!IsWindowVisible(h)||!GetWindowRect(h,out rect)||rect.r-rect.l<300||rect.b-rect.t<160)continue;
            if(r.VisibleMS<0)r.VisibleMS=Math.Round(sw.Elapsed.TotalMilliseconds,1);
            IntPtr res;
            if(SendMessageTimeout(h,0,IntPtr.Zero,IntPtr.Zero,2,20,out res)==IntPtr.Zero) continue;
            r.ReadyMS=Math.Round(sw.Elapsed.TotalMilliseconds,1);
            int pid;GetWindowThreadProcessId(h,out pid);r.Hwnd=h.ToInt64();r.Pid=pid;
            Thread.Sleep(1200);
            using(var owner=Process.GetProcessById(pid)){
              var baseline=mem.ContainsKey(pid)?mem[pid]:new long[]{0,0,0};
              r.CpuMs=Math.Round((owner.TotalProcessorTime.Ticks-baseline[2])/10000d,2);
              r.PrivateMiB=Math.Round((owner.PrivateMemorySize64-baseline[0])/1048576d,2);
              r.WorkingSetMiB=Math.Round((owner.WorkingSet64-baseline[1])/1048576d,2);
              r.Status=mem.ContainsKey(pid)?"Shared":"New";
            }
            return r;
          }
          Thread.Sleep(3);
        }
      }
      return r;
   } finally {timeEndPeriod(1);}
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
               r.ReadyMS=Math.Round(sw.Elapsed.TotalMilliseconds,1);
               if(StartupOnly && !QueryProcessCycleTime(p.Handle,out r.ReadyCycles))
                   throw new Exception("Cannot read startup CPU cycle count");
               break;
            }
         }
         Thread.Sleep(3);
      }
      if(!StartupOnly && r.ReadyMS>=0) Thread.Sleep(1200);
      if(p.HasExited){r.Status="Exited "+p.ExitCode;return r;}
      h=Find(p.Id);
      if(h==IntPtr.Zero){r.Status="No window";return r;}
      p.Refresh();
      r.CpuMs=Math.Round(p.TotalProcessorTime.TotalMilliseconds,2);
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

$keys=@($bins.Keys)
$series=[guid]::NewGuid().ToString('N').Substring(0,8)
for($pass=0;$pass -le $Rounds;$pass++){
  foreach($d in $folders){
   $size=(Get-ChildItem -LiteralPath $d -Force).Count
   for($k=0;$k -lt $keys.Count;$k++){
      $key=$keys[($k+$pass)%$keys.Count]
      $exe=(Resolve-Path $bins[$key]).Path
      $iso="$root\profile\$key\$size"
      # Use a fresh roaming profile for each window so restored tabs cannot accumulate.
      # Keep the local GPU shader cache between launches.
      $roaming="AppData\R$series-$pass"
      foreach($x in $roaming,'AppData\Local','Temp','Desktop','Documents','Downloads'){[IO.Directory]::CreateDirectory("$iso\$x")|Out-Null}
      $start=[Diagnostics.ProcessStartInfo]::new($exe)
      $start.ArgumentList.Add($d)
      $start.WorkingDirectory=$d
      $start.UseShellExecute=$false
      if($key -in 'Windows','Shell'){
        $start.ArgumentList.Clear(); $start.Arguments='/n,"'+$d+'"'
        $opener=$null
        if($ShellOnly -or $key -eq 'Shell'){$opener=[Action]{ $sh.Open($d) }}
        $r=[BenchWindows]::Explorer($start,$opener)
        $owned=@($sh.Windows() | Where-Object { $_.HWND -eq $r.Hwnd })
        if($owned.Count -ne 1 -or $owned[0].Document.Folder.Self.Path -ne $d){throw "Unverified Explorer window. Stopping without closing it."}
        $owned[0].Quit()
        Start-Sleep -Milliseconds 650
      }else{
      $start.Environment['VEYNDIR_NO_WELCOME']='1'
      $start.Environment['APPDATA']="$iso\$roaming"
      $start.Environment['LOCALAPPDATA']="$iso\AppData\Local"
      $start.Environment['HOME']=$iso
      $start.Environment['USERPROFILE']=$iso
      $start.Environment['TEMP']="$iso\Temp"
      $start.Environment['TMP']="$iso\Temp"
      $start.Environment['XDG_CONFIG_HOME']="$iso\$roaming"
      $start.Environment['XDG_CACHE_HOME']="$iso\AppData\Local"
      $start.Environment['XDG_DATA_HOME']="$iso\AppData\Local"
      [BenchWindows]::StartupOnly=$StartupOnly.IsPresent
      $r=[BenchWindows]::Run($start)
      }
      $item=[pscustomobject]@{App=$key;Items=$size;Pass=$pass;Status=$r.Status;VisibleMs=$r.VisibleMS;ReadyMs=$r.ReadyMS;PrivateMiB=$r.PrivateMiB;WorkingSetMiB=$r.WorkingSetMiB}
      if($ExplorerOnly){
         $expected=@{Veyndir="OK";Windows="New";Shell="Shared"}
         if($r.Status -ne $expected[$key]){throw "Unexpected process mode for $key ($($r.Status))"}
         $item|Add-Member -NotePropertyName CpuMs -NotePropertyValue $r.CpuMs
      }
      if($StartupOnly){$item=$item|Select-Object App,Items,Pass,Status,VisibleMs,ReadyMs,@{n='ReadyCycles';e={$r.ReadyCycles}}}
      $item|Export-Csv -LiteralPath $Out -NoTypeInformation -Append
      "$pass $key $size $($r.Status) $($r.ReadyMS) $($r.PrivateMiB) $($r.WorkingSetMiB)"
      Start-Sleep -Milliseconds 180
   }
  }
}

foreach($d in $folders){
  $n=[int](Split-Path $d -Leaf).Split('-')[1]
  for($i=0;$i -lt $n;$i++){[IO.File]::Delete("$d\$i.txt")}
  [IO.Directory]::Delete($d)
}
Write-Host "Temporary application profiles remain in $root"
