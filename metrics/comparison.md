# Five file managers on Windows 11

[Back to Veyndir](../README.md) · [Rotating runs](comparison.csv) · [Existing shell runs](shell.csv) · [Test script](../scripts/compare.ps1)

On this PC Veyndir reached a responding window first in both sets of medians. Among the other Blood apps, VeinExplorer was quickest and Opah had the smallest working set. Opening an extra folder window inside the running Windows shell added less private memory than launching a separate Veyndir process.

## Responding window and memory

| App and launch mode | 100 files | 2,000 files | Private MiB (100 / 2,000) | Working set MiB (100 / 2,000) |
| --- | ---: | ---: | ---: | ---: |
| Veyndir 0.8.0 | 141.4 ms | 163.0 ms | 5.41 / 5.57 | 26.40 / 26.56 |
| VeinExplorer 0.4.1 | 199.8 ms | 208.3 ms | 173.98 / 173.67 | 159.96 / 159.16 |
| Blood Explorer v0.2.0 | 215.3 ms | 265.0 ms | 142.65 / 142.43 | 143.31 / 143.57 |
| Opah v0.1.1 | 239.5 ms | 253.4 ms | 134.31 / 140.94 | 94.76 / 95.30 |
| Windows Explorer, new process | 771.5 ms | 635.3 ms | 180.32 / 180.54 | 259.30 / 257.48 |
| Windows Explorer, existing shell **(memory delta)** | 614.7 ms | 554.9 ms | +2.16 / +1.78 | +5.34 / +3.45 |

Only the last row subtracts a baseline. Each column reports the median of five warm launches after one discarded warm-up per folder. Decimal commas in the CSV are quoted. Windows 11 build 26300, explorer.exe file version 10.0.26100.1421, Ryzen AI Max+ 395. Recorded 31 December 2026.

| Window visible | 100 files | 2,000 files |
| --- | ---: | ---: |
| Veyndir | 100.2 ms | 110.5 ms |
| VeinExplorer | 156.6 ms | 171.2 ms |
| Blood Explorer | 167.9 ms | 213.4 ms |
| Opah | 155.6 ms | 189.3 ms |
| Windows Explorer, new process | 766.0 ms | 635.1 ms |
| Windows Explorer, existing shell | 502.5 ms | 458.4 ms |

## Choosing by workflow

These are documented capabilities of the tested versions. Only the launch and memory numbers above come from this comparison test. Support for individual features depends on OS and configuration.

| App | Reasons to try it | Where to check the details |
| --- | --- | --- |
| Veyndir | Inline folder totals with partial results, folder-only quick path, temporary shelf across tabs, Space previews, two panes, optional Win+E | [0.8.0 guide](../docs/Handbuch.md) |
| Blood Explorer | A focused details view with tabs, favorites, light and dark modes, name filtering and safeguards for conflicting copies | [v0.2.0 README](https://github.com/DhruvProgrammer/blood-explorer/tree/v0.2.0#readme) |
| Opah | Duplicate finder, tags, regex filters, converters, password-protected archives, two panes and 49 languages. The project identifies Linux as its primary platform. | [v0.1.1 README and Windows status](https://github.com/regueiroangel/opah/tree/v0.1.1#readme) |
| VeinExplorer | Two panes, nested archives with an external tool, appearance customization and optional Windows folder and dialog integration | [0.4.1 README](https://github.com/davidsmorais/vein/tree/0.4.1#readme) |
| Windows Explorer | Built-in shell integration, OneDrive, Home, Gallery and native archive handling including ZIP, RAR, 7z and TAR on Windows 11 24H2 | [Microsoft guide](https://support.microsoft.com/en-us/windows/file-explorer-in-windows-ef370130-1cca-9dc5-e0df-2f7416fe1cb1) · [Archives](https://support.microsoft.com/en-us/windows/experience/storage-filemanagement/zip-and-unzip-files) |

## What the timer actually measures

- In each round the script rotates launch order, supplying the same flat local folder of 100 or 2,000 empty TXT files as argument and working directory. Apps keep their default window sizes. For the four standalone programs, environment variables point to temporary profiles, with a fresh roaming directory per launch and a reusable local cache. Veyndir skips the tour. This does not isolate registry settings or guarantee identical startup work.
- From the launch request the script polls for a visible top-level window of at least 300 × 160 pixels and then a successful WM_NULL reply. The two timings tell you when the app has a window and when its message loop answers. They cannot establish when every row is painted, how fast scrolling feels, or how quickly a copy or search finishes. Folder arguments are supplied to every app. Only the Windows paths are additionally verified through Shell automation.
- Private bytes measure committed private memory. Working set includes shared resident pages. They overlap. Samples cover the window-owning process 1.2 seconds after response, excluding separate GPU allocations and other processes. End-to-end system impact may differ. The measurements here are a separate session from the standalone benchmarks on the front page.
- Windows was first launched through `explorer.exe /n,"<folder>"`. The window belonged to a new process in every run. A second series used `Shell.Application.Open` with freshly generated, equivalent folders. Each window then belonged to an existing process. Its before/after delta includes cache reuse and unrelated shell activity. It is not the total footprint of Explorer. Both methods include launch overhead. Neither measures switching tabs or pressing Win+E.
- Results can vary substantially. For example, the five 100-file Opah response times span 211–926 ms. Windows new-process times span 584–1,963 ms. Do not interpret the faster Explorer result for the larger folder as an effect of adding files.

## Repeat the test

Use an interactive Windows desktop and PowerShell 7.3+. Get the Windows binaries from [Veyndir](https://github.com/kveikstudio/Veyndir/releases/tag/v0.8.0), [Blood Explorer](https://github.com/DhruvProgrammer/blood-explorer/releases/tag/v0.2.0), [Opah](https://github.com/regueiroangel/opah/releases/tag/v0.1.1) and [VeinExplorer](https://github.com/davidsmorais/vein/releases/tag/0.4.1). Use the GUI executable for Opah. The Blood Explorer release tag is v0.2.0 although its EXE metadata reports 0.1.0.

Close other copies of the test apps first. Avoid opening windows or interacting with them during the test. The script closes its standalone test processes, forcibly if they do not exit, and closes only verified new Explorer windows. Temporary profiles remain in the directory printed at completion.

```powershell
$apps = @{
  Veyndir = 'C:\Apps\Veyndir\Veyndir.exe'
  BloodExplorer = 'C:\Apps\blood-explorer.exe'
  Opah = 'C:\Apps\opah\opah.exe'
  VeinExplorer = 'C:\Apps\VeinExplorer.exe'
}
./scripts/compare.ps1 @apps -Out comparison.csv
./scripts/compare.ps1 @apps -ShellOnly -Out shell.csv
```

Use a new PowerShell session for each invocation if modifying the embedded C# probe. No third-party executables are redistributed here.
