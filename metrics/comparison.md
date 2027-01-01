# Five Windows file managers compared

[Back to Veyndir](../README.md) · [Mixed runs](comparison-0.21.csv) · [Shared shell](shell-0.21.csv) · [Direct comparison](pair-0.21.csv) · [Thumbnails](#thumbnail-memory) · [Reproduce](#repeat-the-test)

## Responding window and memory

Medians from three launches per folder after one warm-up on one Windows 11 PC. Launch order rotated. This PC was under varying load. The [previous report](https://github.com/kveikstudio/Veyndir/blob/v0.20.0/metrics/comparison.md) was measured separately. Baseline is the 0.20.0 release executable throughout.

| App | Responding, 100 | Responding, 2,000 | Private MiB (100 / 2,000) | Working set MiB (100 / 2,000) |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.21.0** | 115.9 ms | 165.9 ms | 3.55 / 3.75 | 22.86 / 23.09 |
| Veyndir 0.20.0 | 116.8 ms | 110.9 ms | 3.61 / 3.71 | 22.71 / 22.86 |
| Blood Explorer v0.2.0 | 246.7 ms | 342.8 ms | 143.71 / 142.41 | 144.05 / 143.56 |
| Opah v0.1.1 | 276.6 ms | 483.5 ms | 133.67 / 141.33 | 94.06 / 93.69 |
| VeinExplorer 0.4.1 | 204.3 ms | 204.6 ms | 173.84 / 173.52 | 161.95 / 160.92 |
| Windows Explorer, new process | 569 ms | 677 ms | 172.58 / 173.28 | 252.42 / 250.84 |
| Windows Explorer, existing shell (memory delta) | 621.6 ms | 852.3 ms | 1.51 / 2.42 | 9.11 / 8.77 |

Only the last row measures additional memory in an existing process. Other rows show process totals. The mixed test has few samples. For release comparisons, use the larger paired series below.

## 0.20.0 and 0.21.0 head to head

The [Blood migration](../docs/Blood.md) removed the remaining 2,620 C lines. The executable changed from 940 to 939 KiB. SHA-256 of the tested 0.21.0 EXE is `35e7b7b901e7e2f07241aeaf2ba1ca4f293ee72bb7d37958caa5472efcd8aa73`.

All arrows show 0.20.0 → 0.21.0. The rapid and repeat series each used 21 launches per folder and executable. The pair series used five and waited another 1.2 seconds to sample memory. Each series excludes one warm-up per folder and build. The startup runs also sample process cycles after the first window response. Cycle counts depend on the machine and clock behavior.

| Series | Files | Visible (ms) | Responsive (ms) | Private MiB | Million CPU cycles |
| --- | ---: | ---: | ---: | ---: | ---: |
| [rapid](rapid-0.21.csv) | 100 | 53.3 → 53.1 | 81.5 → 84.3 | — | 176 → 182.5 |
| [rapid](rapid-0.21.csv) | 2000 | 53.7 → 52.7 | 83.7 → 84.7 | — | 183.1 → 186.9 |
| [repeat](repeat-0.21.csv) | 100 | 96.3 → 88.6 | 157.1 → 144.4 | — | 235.6 → 241.9 |
| [repeat](repeat-0.21.csv) | 2000 | 84.1 → 94.2 | 132 → 166.2 | — | 236.2 → 251.5 |
| [pair](pair-0.21.csv) | 100 | 50.9 → 55.8 | 76.4 → 85.3 | 3.56 → 3.57 | — |
| [pair](pair-0.21.csv) | 2000 | 50.3 → 56.8 | 78.4 → 95.4 | 3.72 → 3.75 | — |

Private memory rose by 0.01 MiB at 100 files and 0.03 MiB at 2,000 files. Startup at 100 files varied by series. At 2,000 files the new version responded more slowly in both series, by 1.0 and 34.2 ms. Background load varied substantially.

## Large folder and regex filtering

Five measured runs after warm-up. Each run loads 20,000 local empty files. The script waits for the full list count, filters to 1,000 matches and clears the filter. Sequential names may already be ordered. The list count can be complete before painting finishes. CPU cycles were sampled at full count.

| Build | Full list | Private MiB | Working set MiB | Regex | Clear filter | Million CPU cycles |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [0.20.0](large-0.21.csv) | 158.89 ms | 5.652 | 24.617 | 7.33 ms | 13.58 ms | 335.4 |
| [0.21.0](large-0.21.csv) | 214.52 ms | 5.66 | 24.781 | 7.76 ms | 19.39 ms | 401.7 |

The new build took 55.63 ms longer to reach the full count in this test and used more CPU cycles. Clearing the filter was also slower. The memory difference was 0.008 MiB. This workload is a regression relative to 0.20.0.

## Thumbnail memory

**Ctrl+G** switches views. **Ctrl+wheel** scales the gallery between 55% and 180%. In **Settings → Thumbnails** you can enable small photos in Details, turn off video, PDF or folder previews individually, disable the Windows cache lookup or disable zoom and reset its value. Only small photos in Details start disabled.

Windows cache hits reuse existing thumbnails. On misses, Windows image codecs handle photos, and a short-lived copy of Veyndir handles a local video or the first page of a local PDF (up to 16 MiB). Each such decode has a five-second timeout. Video duration appears when available. Folder covers inspect at most 64 entries directly inside each visible folder on a fixed drive and try up to two photos. This can add disk reads even if folder totals are disabled. Reparse points and offline placeholders retain icons. The image decoder skips files over 64 MiB, 64 megapixels or 65,535 pixels per side.

[Three gallery runs](gallery-0.21.csv) used 144 synthetic JPEGs per run. These figures are medians for the main process at each stage. The pixel cache holds up to 144 images of 168 × 118 pixels, or 10.89 MiB. Additional memory includes codec and UI allocations.

| Stage | Private MiB | Working set MiB |
| --- | ---: | ---: |
| Default details | 3.56 | 22.93 |
| Gallery, first screen | 6.1 | 27.22 |
| After scrolling through 144 JPEGs | 15.27 | 36.4 |
| Back to details after 5.4 seconds | 4.46 | 25.86 |

A separate mixed-media run displayed folder covers, JPEGs, PDF and video thumbnails. The short-lived decoder process reached a sampled 41.50 MiB of private memory. Polling can miss higher peaks. The test also verified changing zoom and resetting to the original spacing.


To repeat, use a test folder with at least 15 entries, close other copies of the test executable and run `./scripts/test-thumbnails.ps1 -Exe $apps.Veyndir -Folder C:\Samples\Media -Output Trial`. The script temporarily changes two thumbnail preferences, restores them on exit and writes screenshots under `.build/Veyndir`. Review screenshots for private paths before sharing.

## Choosing by workflow

These are documented capabilities of the tested versions. Only the launch and memory numbers above come from this comparison test. Support for individual features depends on OS and configuration.

| App | Reasons to try it | Where to check the details |
| --- | --- | --- |
| Veyndir | Zoomable mixed-media tiles, cached folder sizes, quick path, temporary shelf, regex, color tags, duplicate finder, Space previews and optional Windows dialog helper | [0.21.0 guide](../docs/Handbuch.md) |
| Blood Explorer | A focused details view with tabs, favorites, light and dark modes, name filtering and safeguards for conflicting copies | [v0.2.0 README](https://github.com/DhruvProgrammer/blood-explorer/tree/v0.2.0#readme) |
| Opah | Duplicate finder, tags, regex filters, converters, password-protected archives, two panes and 49 languages. The project identifies Linux as its primary platform. | [v0.1.1 README and Windows status](https://github.com/regueiroangel/opah/tree/v0.1.1#readme) |
| VeinExplorer | Two panes, nested archives with an external tool, appearance customization and optional Windows folder and dialog integration | [0.4.1 README](https://github.com/davidsmorais/vein/tree/0.4.1#readme) |
| Windows Explorer | Built-in shell integration, OneDrive, Home, Gallery and native archive handling including ZIP, RAR, 7z and TAR on Windows 11 24H2 | [Microsoft guide](https://support.microsoft.com/en-us/windows/file-explorer-in-windows-ef370130-1cca-9dc5-e0df-2f7416fe1cb1) · [Archives](https://support.microsoft.com/en-us/windows/experience/storage-filemanagement/zip-and-unzip-files) |

## Direct Windows Explorer test

The [README table](../README.md#veyndir-vs-windows-file-explorer) uses [a separate six-round run](explorer-0.21.csv) with three methods in rotation for each folder size. Pass zero warms the caches. Each cell is the median of passes one through five. Use this command with the extracted 0.21.0 release.

```powershell
./scripts/compare.ps1 -ExplorerOnly -Veyndir C:\Apps\Veyndir\Veyndir.exe -Rounds 5 -Out explorer-0.21.csv
```

The test confirms that the two Explorer methods actually produced a new process and a reused process respectively. It aborts on a mismatch. The path of each new Explorer window is checked before closing it. The script samples the cumulative kernel and user CPU time of the window-owning process, using `Process.TotalProcessorTime`. It subtracts the pre-open reading for a reused shell. On this system the counter advances in roughly 15.6 ms steps. The measurement is CPU time for opening the folder and the next 1.2 seconds after the first response. It does not measure sustained idle utilization. Other processes such as the Shell launcher and out-of-process extensions are outside the sample. Private bytes measure committed private memory. The working set includes resident shared pages.

## What the timer actually measures

- In each round the script rotates launch order, supplying the same flat local folder of 100 or 2,000 empty TXT files as argument and working directory. Apps keep their default window sizes. For both Veyndir builds and the three other standalone programs, environment variables point to temporary profiles, with a fresh roaming directory per launch and a reusable local cache. Veyndir skips the tour. This does not isolate registry settings or guarantee identical startup work.
- From the launch request the script polls for a visible top-level window of at least 300 × 160 pixels and then a successful WM_NULL reply. The two timings tell you when the app has a window and when its message loop answers. They cannot establish when every row is painted, how fast scrolling feels, or how quickly a copy or search finishes. Folder arguments are supplied to every app. Only the Windows paths are additionally verified through Shell automation.
- Private bytes measure committed private memory. Working set includes shared resident pages. They overlap. Samples cover the window-owning process 1.2 seconds after response, excluding separate GPU allocations and other processes. End-to-end system impact may differ.
- The mixed run launched Windows through `explorer.exe /n,"<folder>"`. The window belonged to a new process in every run. A separate series used `Shell.Application.Open` with freshly generated, equivalent folders. Each window then belonged to an existing process. Its before/after delta includes cache reuse and unrelated shell activity. It is not the total footprint of Explorer. Both methods include launch overhead. Neither measures switching tabs or pressing Win+E.
- Timing ranges include measured launches, even outliers. The two folder sizes are separate samples. Compare similar columns and allow for changing background activity.

## Repeat the test

Use an interactive Windows desktop and PowerShell 7.3+. Get the Windows binaries from [Veyndir 0.21.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.21.0), [Veyndir 0.20.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.20.0), [Blood Explorer](https://github.com/DhruvProgrammer/blood-explorer/releases/tag/v0.2.0), [Opah](https://github.com/regueiroangel/opah/releases/tag/v0.1.1) and [VeinExplorer](https://github.com/davidsmorais/vein/releases/tag/0.4.1). Use the GUI executable for Opah. The Blood Explorer release tag is v0.2.0 although its EXE metadata reports 0.1.0.

Close other copies of the test apps first. Avoid opening windows or interacting with them during the test. The script closes its standalone test processes, forcibly if they do not exit, and closes only verified new Explorer windows. Temporary profiles remain in the directory printed at completion.

```powershell
$apps = @{
  Veyndir = 'C:\Apps\Veyndir\Veyndir.exe'
  Baseline = 'C:\Apps\Veyndir200\Veyndir.exe'
  BloodExplorer = 'C:\Apps\blood-explorer.exe'
  Opah = 'C:\Apps\opah\opah.exe'
  VeinExplorer = 'C:\Apps\VeinExplorer.exe'
}
./scripts/compare.ps1 @apps -Rounds 3 -Out comparison-0.21.csv
./scripts/compare.ps1 @apps -ShellOnly -Rounds 3 -Out shell-0.21.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 21 -Out rapid-0.21.csv
./scripts/compare.ps1 @apps -PairOnly -Rounds 5 -Out pair-0.21.csv
./scripts/benchmark-large.ps1 -Veyndir $apps.Veyndir -Baseline $apps.Baseline -Rounds 5 -Out large-0.21.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Rounds 3 -Out gallery-0.21.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 21 -Out repeat-0.21.csv
```

Use a fresh PowerShell process for each invocation. No third-party file managers are redistributed.
