# Five Windows file managers compared

[Back to Veyndir](../README.md) · [Mixed runs](comparison-0.19.csv) · [Shared shell](shell-0.19.csv) · [Direct comparison](pair-0.19.csv) · [Thumbnails](#thumbnail-memory) · [Reproduce](#repeat-the-test)

## Responding window and memory

Medians from three measured launches per folder after one warm-up, on one Windows 11 PC. The order rotated in each round. The machine was under variable load, with 84% CPU utilization in one sample. Results in the [previous report](https://github.com/kveikstudio/Veyndir/blob/v0.18.0/metrics/comparison.md) were collected under different conditions.

| App | Responding, 100 | Responding, 2,000 | Private MiB (100 / 2,000) | Working set MiB (100 / 2,000) |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.19.0** | 154.5 ms | 161.0 ms | 3.54 / 3.70 | 22.64 / 22.84 |
| Veyndir 0.18.0 | 111.7 ms | 161.7 ms | 3.57 / 3.73 | 22.57 / 22.71 |
| Blood Explorer v0.2.0 | 257.8 ms | 284.1 ms | 142.26 / 143.39 | 144.01 / 143.50 |
| Opah v0.1.1 | 301.7 ms | 323.9 ms | 133.31 / 142.01 | 93.87 / 93.31 |
| VeinExplorer 0.4.1 | 319.9 ms | 253.9 ms | 172.93 / 173.70 | 161.22 / 160.59 |
| Windows Explorer, new process | 619.3 ms | 824.2 ms | 170.55 / 170.16 | 249.93 / 246.90 |
| Windows Explorer, existing shell (memory delta) | 483.3 ms | 528.1 ms | +1.52 / +1.51 | +9.74 / +8.73 |

Only the last row measures additional memory in an existing process. Other rows show process totals. The mixed test uses the previous public release as Baseline. The narrower tests below use the immediately preceding development build.

## Direct comparison with the previous Blood port

[Commit b62e567](https://github.com/kveikstudio/Veyndir/commit/b62e567) contained 66.6% Blood by source lines. The [0.19.0 build](../docs/Blood.md) reaches 81.3%. Its executable grew from 873 to 932.5 KiB. SHA-256 of the tested executable is `3fb7b4baf0b7ae72c176181b5b589afe0e22316e21f4e9769dabb6660d9facf6`.

The two startup series used 21 warm launches per folder per build, alternating the order. The second series followed the other benchmarks. The paired memory series used five launches per folder per build and waited 1.2 seconds before sampling. The table shows medians in milliseconds and MiB.

| Series | Files | Visible, previous → new | Responsive, previous → new | Private MiB, previous → new |
| --- | ---: | ---: | ---: | ---: |
| [Startup](rapid-0.19.csv) | 100 | 78.1 → 83.5 | 129.6 → 149.3 | — |
| Startup | 2,000 | 93.2 → 94.3 | 149.0 → 160.4 | — |
| [Repeat](repeat-0.19.csv) | 100 | 52.7 → 53.2 | 90.2 → 82.2 | — |
| Repeat | 2,000 | 52.3 → 58.3 | 83.2 → 89.3 | — |
| [Memory](pair-0.19.csv) | 100 | 145.0 → 103.1 | 201.9 → 159.9 | 3.57 → 3.55 |
| Memory | 2,000 | 101.6 → 90.8 | 162.3 → 142.9 | 3.71 → 3.73 |

The first startup series was slower for 0.19.0, while the shorter memory series favored it. With 2,000 files, response time ranged from 86.4 to 494.4 ms for 0.19.0 in the first series. Background activity makes small timing differences difficult to interpret. The paired working set rose by 0.03 MiB at 100 files and 0.05 MiB at 2,000 files.

## Large folder and regex filtering

[Five measured runs](large-0.19.csv) after warm-up, with 20,000 local empty files. The script waits for the full list count, filters to 1,000 matches and clears the filter. Sequential names may already be ordered. The list count can be complete before painting finishes.

| Build | Full list | Private MiB | Working set MiB | Regex | Clear filter |
| --- | ---: | ---: | ---: | ---: | ---: |
| b62e567 | 230.43 ms | 5.633 | 24.531 | 7.94 ms | 13.12 ms |
| 0.19.0 | 212.36 ms | 5.664 | 24.605 | 7.46 ms | 12.91 ms |


## Thumbnail memory

**Ctrl+G** switches views. **Ctrl+wheel** scales the gallery between 55% and 180%. In **Settings → Thumbnails** you can enable small photos in Details, turn off video, PDF or folder previews individually, disable the Windows cache lookup or disable zoom and reset its value. Only small photos in Details start disabled.

Windows cache hits reuse existing thumbnails. On misses, Windows image codecs handle photos, and a short-lived copy of Veyndir handles a local video or the first page of a local PDF (up to 16 MiB). Each such decode has a five-second timeout. Video duration appears when available. Folder covers inspect at most 64 entries directly inside each visible folder on a fixed drive and try up to two photos. This can add disk reads even if folder totals are disabled. Reparse points and offline placeholders retain icons. The image decoder skips files over 64 MiB, 64 megapixels or 65,535 pixels per side.

[Three gallery runs](gallery-0.19.csv) used 144 synthetic JPEGs per run. These figures are medians for the main process at each stage. The pixel cache holds up to 144 images of 168 × 118 pixels, or 10.89 MiB. Additional memory includes codec and UI allocations.

| Stage | Private MiB | Working set MiB |
| --- | ---: | ---: |
| Default details | 3.62 | 22.75 |
| Gallery, first screen | 6.13 | 27.07 |
| After scrolling through 144 JPEGs | 15.29 | 36.27 |
| Back to details after 5.4 seconds | 5.36 | 25.68 |

A separate mixed-media run displayed folder covers, JPEGs, PDF and video thumbnails. The short-lived decoder process reached a sampled 44.98 MiB of private memory. Polling can miss higher peaks. The test also verified changing zoom and resetting to the original spacing.


To repeat, use a test folder with at least 15 entries, close other copies of the test executable and run `./scripts/test-thumbnails.ps1 -Exe $apps.Veyndir -Folder C:\Samples\Media -Output Trial`. The script temporarily changes two thumbnail preferences, restores them on exit and writes screenshots under `.build/Veyndir`. Review screenshots for private paths before sharing.

## Choosing by workflow

These are documented capabilities of the tested versions. Only the launch and memory numbers above come from this comparison test. Support for individual features depends on OS and configuration.

| App | Reasons to try it | Where to check the details |
| --- | --- | --- |
| Veyndir | Zoomable mixed-media tiles, cached folder sizes, quick path, temporary shelf, regex, color tags, duplicate finder, Space previews and optional Windows dialog helper | [0.19.0 guide](../docs/Handbuch.md) |
| Blood Explorer | A focused details view with tabs, favorites, light and dark modes, name filtering and safeguards for conflicting copies | [v0.2.0 README](https://github.com/DhruvProgrammer/blood-explorer/tree/v0.2.0#readme) |
| Opah | Duplicate finder, tags, regex filters, converters, password-protected archives, two panes and 49 languages. The project identifies Linux as its primary platform. | [v0.1.1 README and Windows status](https://github.com/regueiroangel/opah/tree/v0.1.1#readme) |
| VeinExplorer | Two panes, nested archives with an external tool, appearance customization and optional Windows folder and dialog integration | [0.4.1 README](https://github.com/davidsmorais/vein/tree/0.4.1#readme) |
| Windows Explorer | Built-in shell integration, OneDrive, Home, Gallery and native archive handling including ZIP, RAR, 7z and TAR on Windows 11 24H2 | [Microsoft guide](https://support.microsoft.com/en-us/windows/file-explorer-in-windows-ef370130-1cca-9dc5-e0df-2f7416fe1cb1) · [Archives](https://support.microsoft.com/en-us/windows/experience/storage-filemanagement/zip-and-unzip-files) |

## What the timer actually measures

- In each round the script rotates launch order, supplying the same flat local folder of 100 or 2,000 empty TXT files as argument and working directory. Apps keep their default window sizes. For both Veyndir builds and the three other standalone programs, environment variables point to temporary profiles, with a fresh roaming directory per launch and a reusable local cache. Veyndir skips the tour. This does not isolate registry settings or guarantee identical startup work.
- From the launch request the script polls for a visible top-level window of at least 300 × 160 pixels and then a successful WM_NULL reply. The two timings tell you when the app has a window and when its message loop answers. They cannot establish when every row is painted, how fast scrolling feels, or how quickly a copy or search finishes. Folder arguments are supplied to every app. Only the Windows paths are additionally verified through Shell automation.
- Private bytes measure committed private memory. Working set includes shared resident pages. They overlap. Samples cover the window-owning process 1.2 seconds after response, excluding separate GPU allocations and other processes. End-to-end system impact may differ.
- The mixed run launched Windows through `explorer.exe /n,"<folder>"`. The window belonged to a new process in every run. A separate series used `Shell.Application.Open` with freshly generated, equivalent folders. Each window then belonged to an existing process. Its before/after delta includes cache reuse and unrelated shell activity. It is not the total footprint of Explorer. Both methods include launch overhead. Neither measures switching tabs or pressing Win+E.
- Timing ranges include measured launches, even outliers. The two folder sizes are separate samples. Compare similar columns and allow for changing background activity.

## Repeat the test

Use an interactive Windows desktop and PowerShell 7.3+. Get the Windows binaries from [Veyndir 0.18.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.18.0), [Veyndir 0.19.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.19.0), [Blood Explorer](https://github.com/DhruvProgrammer/blood-explorer/releases/tag/v0.2.0), [Opah](https://github.com/regueiroangel/opah/releases/tag/v0.1.1) and [VeinExplorer](https://github.com/davidsmorais/vein/releases/tag/0.4.1). Use the GUI executable for Opah. The Blood Explorer release tag is v0.2.0 although its EXE metadata reports 0.1.0.

Close other copies of the test apps first. Avoid opening windows or interacting with them during the test. The script closes its standalone test processes, forcibly if they do not exit, and closes only verified new Explorer windows. Temporary profiles remain in the directory printed at completion.

```powershell
$apps = @{
  Veyndir = 'C:\Apps\Veyndir\Veyndir.exe'
  Baseline = 'C:\Apps\Veyndir180\Veyndir.exe'
  BloodExplorer = 'C:\Apps\blood-explorer.exe'
  Opah = 'C:\Apps\opah\opah.exe'
  VeinExplorer = 'C:\Apps\VeinExplorer.exe'
}
./scripts/compare.ps1 @apps -Rounds 3 -Out comparison-0.19.csv
./scripts/compare.ps1 @apps -ShellOnly -Rounds 3 -Out shell-0.19.csv
$apps.Baseline = 'C:\Apps\b62e567\Veyndir.exe'
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 21 -Out rapid-0.19.csv
./scripts/compare.ps1 @apps -PairOnly -Rounds 5 -Out pair-0.19.csv
./scripts/benchmark-large.ps1 -Veyndir $apps.Veyndir -Baseline $apps.Baseline -Rounds 5 -Out large-0.19.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Rounds 3 -Out gallery-0.19.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 21 -Out repeat-0.19.csv
```

Build b62e567 separately from source. Use a fresh PowerShell process for each invocation. No third-party file managers are redistributed.
