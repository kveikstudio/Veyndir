# Five Windows file managers compared

[Back to Veyndir](../README.md) · [Mixed runs](comparison-0.20.csv) · [Shared shell](shell-0.20.csv) · [Direct comparison](pair-0.20.csv) · [Thumbnails](#thumbnail-memory) · [Reproduce](#repeat-the-test)

## Responding window and memory

Medians from three launches per folder after one warm-up, on one Windows 11 PC. Launch order rotated. This PC was under varying load. The [previous report](https://github.com/kveikstudio/Veyndir/blob/v0.19.0/metrics/comparison.md) was measured separately. All current series use the same 0.19.0 release executable as Baseline.

| App | Responding, 100 | Responding, 2,000 | Private MiB (100 / 2,000) | Working set MiB (100 / 2,000) |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.20.0** | 145.4 ms | 316 ms | 3.57 / 3.71 | 22.69 / 22.83 |
| Veyndir 0.19.0 | 133.2 ms | 138.9 ms | 3.58 / 3.68 | 22.71 / 22.79 |
| Blood Explorer v0.2.0 | 345.1 ms | 372.5 ms | 142.64 / 142.67 | 143.53 / 143.53 |
| Opah v0.1.1 | 293.8 ms | 327.8 ms | 133.39 / 140.57 | 92.88 / 94.66 |
| VeinExplorer 0.4.1 | 317.6 ms | 390.2 ms | 172.91 / 173.35 | 160.21 / 162.4 |
| Windows Explorer, new process | 882.9 ms | 773.2 ms | 164.8 / 167.96 | 240.73 / 247 |
| Windows Explorer, existing shell (memory delta) | 507.1 ms | 330.8 ms | 1.5 / 1.57 | 4.61 / 3.25 |

Only the last row measures additional memory in an existing process. Other rows show process totals. The mixed test has few samples. For release comparisons, use the larger paired series below.

## 0.19.0 and 0.20.0 head to head

The [Blood port](../docs/Blood.md) reduced C from 3,746 to 2,620 source lines. The executable grew from 932.5 to 940 KiB. SHA-256 of the tested 0.20.0 executable is `9aa7e9acd63d2d08da9a67bd67e1363125f95526a068048ec389ef46ca9b2bd0`.

All arrows show 0.19.0 → 0.20.0. The rapid and repeat series each used 21 launches per folder and executable. The pair series used five and waited another 1.2 seconds to sample memory. Each series excludes one warm-up per folder and build. A final confirmation used 31 launches per build and folder. The repeat and confirmation series also sample process cycles after the first window response. Cycle counts depend on the machine and clock behavior and do not directly translate to milliseconds.

| Series | Files | Visible (ms) | Responsive (ms) | Private MiB | Million CPU cycles |
| --- | ---: | ---: | ---: | ---: | ---: |
| [rapid](rapid-0.20.csv) | 100 | 59.9 → 61.9 | 92.2 → 98.3 | — | — |
| [rapid](rapid-0.20.csv) | 2000 | 56.6 → 66.4 | 89.2 → 110.7 | — | — |
| [repeat](repeat-0.20.csv) | 100 | 62.7 → 64.3 | 106.7 → 100.4 | — | 206.4 → 208.5 |
| [repeat](repeat-0.20.csv) | 2000 | 66.2 → 89.2 | 103.4 → 143.5 | — | 201.3 → 246.2 |
| [confirm](confirm-0.20.csv) | 100 | 101.5 → 89.3 | 161.1 → 154 | — | 259.5 → 254.1 |
| [confirm](confirm-0.20.csv) | 2000 | 107.6 → 92.6 | 179 → 151.4 | — | 265.7 → 261 |
| [pair](pair-0.20.csv) | 100 | 55.4 → 54.4 | 87.7 → 86.7 | 3.56 → 3.57 | — |
| [pair](pair-0.20.csv) | 2000 | 59.3 → 67.7 | 94 → 106.1 | 3.7 → 3.74 | — |

Both 21-launch series showed slower responses with 2,000 files. The 31-launch confirmation reversed that result under higher overall startup latency. Process cycles also changed direction between the repeat and confirmation. The large-folder runs below went in opposite directions too. These results cannot establish a consistent startup improvement or rule out a regression.

## Large folder and regex filtering

Five measured runs, then seven more after the other benchmarks. Each run loads 20,000 local empty files. The script waits for the full list count, filters to 1,000 matches and clears the filter. Sequential names may already be ordered. The list count can be complete before painting finishes. The repeat also samples CPU cycles at full count.

| Build | Full list | Private MiB | Working set MiB | Regex | Clear filter | Million CPU cycles |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [0.19.0](large-0.20.csv) | 213.82 ms | 5.652 | 24.637 | 8.38 ms | 11.89 ms | — |
| [0.20.0](large-0.20.csv) | 280.19 ms | 5.684 | 24.656 | 7.78 ms | 13.29 ms | — |
| [0.19.0](large-repeat-0.20.csv) | 204.54 ms | 5.664 | 24.621 | 7.36 ms | 12.2 ms | 369.5 |
| [0.20.0](large-repeat-0.20.csv) | 166.5 ms | 5.656 | 24.641 | 7.18 ms | 13.14 ms | 349.2 |


## Thumbnail memory

**Ctrl+G** switches views. **Ctrl+wheel** scales the gallery between 55% and 180%. In **Settings → Thumbnails** you can enable small photos in Details, turn off video, PDF or folder previews individually, disable the Windows cache lookup or disable zoom and reset its value. Only small photos in Details start disabled.

Windows cache hits reuse existing thumbnails. On misses, Windows image codecs handle photos, and a short-lived copy of Veyndir handles a local video or the first page of a local PDF (up to 16 MiB). Each such decode has a five-second timeout. Video duration appears when available. Folder covers inspect at most 64 entries directly inside each visible folder on a fixed drive and try up to two photos. This can add disk reads even if folder totals are disabled. Reparse points and offline placeholders retain icons. The image decoder skips files over 64 MiB, 64 megapixels or 65,535 pixels per side.

[Three gallery runs](gallery-0.20.csv) used 144 synthetic JPEGs per run. These figures are medians for the main process at each stage. The pixel cache holds up to 144 images of 168 × 118 pixels, or 10.89 MiB. Additional memory includes codec and UI allocations.

| Stage | Private MiB | Working set MiB |
| --- | ---: | ---: |
| Default details | 3.57 | 22.74 |
| Gallery, first screen | 6.11 | 27.11 |
| After scrolling through 144 JPEGs | 15.3 | 36.25 |
| Back to details after 5.4 seconds | 4.8 | 25.66 |

A separate mixed-media run displayed folder covers, JPEGs, PDF and video thumbnails. The short-lived decoder process reached a sampled 48.92 MiB of private memory. Polling can miss higher peaks. The test also verified changing zoom and resetting to the original spacing.


To repeat, use a test folder with at least 15 entries, close other copies of the test executable and run `./scripts/test-thumbnails.ps1 -Exe $apps.Veyndir -Folder C:\Samples\Media -Output Trial`. The script temporarily changes two thumbnail preferences, restores them on exit and writes screenshots under `.build/Veyndir`. Review screenshots for private paths before sharing.

## Choosing by workflow

These are documented capabilities of the tested versions. Only the launch and memory numbers above come from this comparison test. Support for individual features depends on OS and configuration.

| App | Reasons to try it | Where to check the details |
| --- | --- | --- |
| Veyndir | Zoomable mixed-media tiles, cached folder sizes, quick path, temporary shelf, regex, color tags, duplicate finder, Space previews and optional Windows dialog helper | [0.20.0 guide](../docs/Handbuch.md) |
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

Use an interactive Windows desktop and PowerShell 7.3+. Get the Windows binaries from [Veyndir 0.20.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.20.0), [Veyndir 0.19.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.19.0), [Blood Explorer](https://github.com/DhruvProgrammer/blood-explorer/releases/tag/v0.2.0), [Opah](https://github.com/regueiroangel/opah/releases/tag/v0.1.1) and [VeinExplorer](https://github.com/davidsmorais/vein/releases/tag/0.4.1). Use the GUI executable for Opah. The Blood Explorer release tag is v0.2.0 although its EXE metadata reports 0.1.0.

Close other copies of the test apps first. Avoid opening windows or interacting with them during the test. The script closes its standalone test processes, forcibly if they do not exit, and closes only verified new Explorer windows. Temporary profiles remain in the directory printed at completion.

```powershell
$apps = @{
  Veyndir = 'C:\Apps\Veyndir\Veyndir.exe'
  Baseline = 'C:\Apps\Veyndir190\Veyndir.exe'
  BloodExplorer = 'C:\Apps\blood-explorer.exe'
  Opah = 'C:\Apps\opah\opah.exe'
  VeinExplorer = 'C:\Apps\VeinExplorer.exe'
}
./scripts/compare.ps1 @apps -Rounds 3 -Out comparison-0.20.csv
./scripts/compare.ps1 @apps -ShellOnly -Rounds 3 -Out shell-0.20.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 21 -Out rapid-0.20.csv
./scripts/compare.ps1 @apps -PairOnly -Rounds 5 -Out pair-0.20.csv
./scripts/benchmark-large.ps1 -Veyndir $apps.Veyndir -Baseline $apps.Baseline -Rounds 5 -Out large-0.20.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Rounds 3 -Out gallery-0.20.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 21 -Out repeat-0.20.csv
./scripts/benchmark-large.ps1 -Veyndir $apps.Veyndir -Baseline $apps.Baseline -Rounds 7 -Out large-repeat-0.20.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 31 -Out confirm-0.20.csv
```

Use a fresh PowerShell process for each invocation. No third-party file managers are redistributed.
