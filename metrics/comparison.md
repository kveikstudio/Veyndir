# Five Windows file managers compared

[Back to Veyndir](../README.md) · [Mixed runs](comparison-0.12.csv) · [Shared shell](shell-0.12.csv) · [Direct comparison](pair-0.12.csv) · [Thumbnails](#thumbnail-memory) · [Reproduce](#repeat-the-test)

## Responding window and memory

| App | Responding, 100 | Responding, 2,000 | Private MiB (100 / 2,000) | Working set MiB (100 / 2,000) |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.12.0** | 96.3 ms | 82.5 ms | 3.75 / 3.89 | 24.58 / 24.70 |
| Veyndir 0.11.0 | 98.8 ms | 95.3 ms | 3.71 / 3.88 | 24.55 / 24.73 |
| Blood Explorer v0.2.0 | 166.1 ms | 213.4 ms | 142.13 / 143.19 | 143.27 / 143.59 |
| Opah v0.1.1 | 218.3 ms | 176.6 ms | 133.75 / 140.73 | 94.81 / 95.32 |
| VeinExplorer 0.4.1 | 231.5 ms | 158.4 ms | 173.14 / 173.43 | 159.96 / 160.57 |
| Windows Explorer, new process | 515.1 ms | 510.2 ms | 176.57 / 176.89 | 257.75 / 259.05 |
| Windows Explorer, existing shell (memory delta) | 419.1 ms | 466.3 ms | +1.75 / +4.14 | +6.46 / +10.45 |

The first two columns after the app name are medians to a responding window in folders containing 100 and 2,000 files. Only the last row subtracts a memory baseline. Windows 11 build 26300, explorer.exe file version 10.0.26100.1421, Ryzen AI Max+ 395. Recorded 31 December 2026. Each series excludes one warm-up per folder. Decimal commas in the CSV files are quoted.

| App | Visible, 100 | Visible, 2,000 | Response range, 100 | Response range, 2,000 |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.12.0** | 56.8 ms | 43.8 ms | 82.1–129.4 ms | 78.3–296.3 ms |
| Veyndir 0.11.0 | 55.9 ms | 54.1 ms | 72.9–146.2 ms | 75.7–115.0 ms |
| Blood Explorer v0.2.0 | 124.1 ms | 171.8 ms | 149.5–196.0 ms | 158.6–579.3 ms |
| Opah v0.1.1 | 162.8 ms | 125.3 ms | 186.7–646.5 ms | 165.6–259.2 ms |
| VeinExplorer 0.4.1 | 190.9 ms | 143.3 ms | 146.9–491.0 ms | 120.8–231.3 ms |
| Windows Explorer, new process | 509.5 ms | 502.6 ms | 404.6–1000.7 ms | 405.8–985.5 ms |
| Windows Explorer, existing shell (memory delta) | 332.3 ms | 389.0 ms | 352.4–585.1 ms | 348.5–685.5 ms |

In the five-round comparison, 0.12.0 answered 2.5 ms sooner at 100 files and 12.8 ms sooner at 2,000 files than 0.11.0. Private memory rose by 0.04 and 0.01 MiB respectively. The existing Windows shell row measures changes across the entire shared process. In one run its private memory fell by 17.52 MiB while opening a window. Other rows show total process sizes.

## Veyndir 0.11.0 and 0.12.0 head to head

Ten alternating warm launches per folder and executable. Medians average the central observations.

| Files | Visible, 0.11.0 → 0.12.0 | Responding, 0.11.0 → 0.12.0 | Private MiB, 0.11.0 → 0.12.0 |
| ---: | ---: | ---: | ---: |
| 100 | 82.00 → 78.55 ms | 133.95 → 144.35 ms | 3.740 → 3.730 |
| 2,000 | 99.75 → 85.50 ms | 155.85 → 134.25 ms | 3.865 → 3.880 |

A second series used 25 measured starts per executable and folder without waiting 1.2 seconds to sample memory. [Startup data](rapid-0.12.csv)

| Files | Visible, 0.11.0 → 0.12.0 | Responding, 0.11.0 → 0.12.0 |
| ---: | ---: | ---: |
| 100 | 65.3 → 68.5 ms | 113.9 → 118.3 ms |
| 2,000 | 67.0 → 71.2 ms | 119.2 → 124.5 ms |

In 25 warm starts per folder, median first response took 4.4 ms longer at 100 files and 5.3 ms longer at 2,000 files. The ten-run series above gave a different direction at 2,000 files. Median private memory changed by −0.010 and +0.015 MiB respectively. These measurements do not establish a startup improvement. In the 25-round series, version 0.12.0 answered first in 10 of 25 pairs at 100 files and 12 of 25 pairs at 2,000. The launch tests use explicit paths, so they bypass session restoration.

The unsigned ZIP includes the measured executable from [Windows build 53002139561](https://github.com/kveikstudio/Veyndir/actions/runs/53002139561) and updated documentation and measurements. EXE SHA-256 `8f1ffe08e9128c8f3ee68e136a8255c00c891c313a7b2c391eedf51d6443084e`. See [the Blood migration](../docs/Blood.md) and [the previous startup analysis](https://github.com/kveikstudio/Veyndir/blob/v0.10.1/metrics/comparison.md#where-the-startup-time-went).

## Large folder and regex filtering

[Five alternating runs per build](large-0.12.csv) after one warm-up each. The [large folder test](../scripts/benchmark-large.ps1) creates 20,000 empty TXT files in a temporary directory, waits until the list reports 20,000 entries, measures process memory after another 1.2 seconds, applies a regular expression and clears it. Each run must produce 1,000 matches and restore all 20,000 entries. The sequential, zero-padded names may already be in the requested order. Since 0.11, Veyndir checks adjacent entries using the active comparator and skips a redundant sort only when all entries are ordered. Mixed names and other sort keys may see smaller gains. Times include UI updates. A full count does not guarantee every pixel has been painted.

| Release | Full list | Private MiB | Working set MiB | Regex | Clear filter |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0.11.0 | 195.74 ms | 5.824 | 26.449 | 7.90 ms | 13.66 ms |
| 0.12.0 | 321.75 ms | 5.797 | 26.422 | 7.18 ms | 11.25 ms |

The new build was slower in all five pairs above, so we repeated the test in a fresh directory with [15 measured pairs](repeat-0.12.csv). The large gap did not recur. Version 0.12.0 finished later in 9 of 15 pairs, with a median paired difference of +1.92 ms. The two tables show separate runs under changing system load.

| Release | Full list | Private MiB | Working set MiB | Regex | Clear filter |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0.11.0 | 159.38 ms | 5.809 | 26.465 | 5.76 ms | 7.43 ms |
| 0.12.0 | 159.10 ms | 5.816 | 26.465 | 5.40 ms | 8.11 ms |

## Thumbnail memory

**Ctrl+G** switches views. **Ctrl+wheel** scales the gallery between 55% and 180%. In **Settings → Thumbnails** you can enable small photos in Details, turn off video, PDF or folder previews individually, disable the Windows cache lookup or disable zoom and reset its value. Only small photos in Details start disabled.

Windows cache hits reuse existing thumbnails. On misses, Windows image codecs handle photos, and a short-lived copy of Veyndir handles a local video or the first page of a local PDF (up to 16 MiB). Each such decode has a five-second timeout. Video duration appears when available. Folder covers inspect at most 64 entries directly inside each visible folder on a fixed drive and try up to two photos. This can add disk reads even if folder totals are disabled. Reparse points and offline placeholders retain icons. The image decoder skips files over 64 MiB, 64 megapixels or 65,535 pixels per side.

| Stage | Private MiB | Working set MiB |
| --- | ---: | ---: |
| Default details | 3.70 | 24.58 |
| Gallery, first screen | 6.29 | 29.00 |
| After scrolling through 144 JPEGs | 15.37 | 38.04 |
| Back to details after 5.4 seconds | 4.87 | 27.43 |

The image cache is allocated on demand. Up to 144 scaled images at 168 × 118 pixels and four bytes per pixel need at most 10.89 MiB of cached pixels. Leaving the gallery frees those buffers. Codecs, image lists, in-flight work and allocator overhead affect total memory, so the process can stay above its initial size. The worker exits after four idle seconds.

[Three runs](gallery-0.12.csv) with 144 synthetic 960 × 640 JPEGs each. The [gallery script](../scripts/benchmark-gallery.ps1) switches views, scrolls in steps of nine files, measures at fixed intervals and verifies the active view. These samples are medians, not peak memory or image decode latency.

The 0.11.0 interactive release check also tested mixed thumbnails, gallery zoom and resetting the tile size.

**Earlier mixed media check (0.10.0).** One [interactive check](../scripts/test-thumbnails.ps1) used 12 synthetic JPEGs, a folder with two photos, a PDF and a three-second MP4. Private memory of the main process was 4.38 MiB with detail photos, 6.09 MiB in the gallery and 6.41 MiB at 140% zoom. The two successive decoder processes reached sampled private sizes of 15.50 and 50.05 MiB. Polling can miss higher peaks. These processes exit after decoding. Large videos and complex PDFs may use more.

The list control reported the view change in 13.0 ms and the new zoom spacing in 19.2 ms. A scroll request to item 15 returned in 0.8 ms. These are control responses from one run. Rendering continues asynchronously. In an earlier run some tiles still showed icons after 3.8 seconds. The screenshots allow 7.5 seconds for loading. Large uncached media folders can take longer. Zoom reuses existing pixels, so enlarged thumbnails may look soft.

To repeat, use a test folder with at least 15 entries, close other copies of the test executable and run `./scripts/test-thumbnails.ps1 -Exe $apps.Veyndir -Folder C:\Samples\Media -Output Trial`. The script temporarily changes two thumbnail preferences, restores them on exit and writes screenshots under `.build/Veyndir`. Review screenshots for private paths before sharing.

## Choosing by workflow

These are documented capabilities of the tested versions. Only the launch and memory numbers above come from this comparison test. Support for individual features depends on OS and configuration.

| App | Reasons to try it | Where to check the details |
| --- | --- | --- |
| Veyndir | Zoomable mixed-media tiles, cached folder sizes, quick path, temporary shelf, regex, color tags, duplicate finder, Space previews and optional Windows dialog helper | [0.12.0 guide](../docs/Handbuch.md) |
| Blood Explorer | A focused details view with tabs, favorites, light and dark modes, name filtering and safeguards for conflicting copies | [v0.2.0 README](https://github.com/DhruvProgrammer/blood-explorer/tree/v0.2.0#readme) |
| Opah | Duplicate finder, tags, regex filters, converters, password-protected archives, two panes and 49 languages. The project identifies Linux as its primary platform. | [v0.1.1 README and Windows status](https://github.com/regueiroangel/opah/tree/v0.1.1#readme) |
| VeinExplorer | Two panes, nested archives with an external tool, appearance customization and optional Windows folder and dialog integration | [0.4.1 README](https://github.com/davidsmorais/vein/tree/0.4.1#readme) |
| Windows Explorer | Built-in shell integration, OneDrive, Home, Gallery and native archive handling including ZIP, RAR, 7z and TAR on Windows 11 24H2 | [Microsoft guide](https://support.microsoft.com/en-us/windows/file-explorer-in-windows-ef370130-1cca-9dc5-e0df-2f7416fe1cb1) · [Archives](https://support.microsoft.com/en-us/windows/experience/storage-filemanagement/zip-and-unzip-files) |

## What the timer actually measures

- In each round the script rotates launch order, supplying the same flat local folder of 100 or 2,000 empty TXT files as argument and working directory. Apps keep their default window sizes. For both Veyndir builds and the three other standalone programs, environment variables point to temporary profiles, with a fresh roaming directory per launch and a reusable local cache. Veyndir skips the tour. This does not isolate registry settings or guarantee identical startup work.
- From the launch request the script polls for a visible top-level window of at least 300 × 160 pixels and then a successful WM_NULL reply. The two timings tell you when the app has a window and when its message loop answers. They cannot establish when every row is painted, how fast scrolling feels, or how quickly a copy or search finishes. Folder arguments are supplied to every app. Only the Windows paths are additionally verified through Shell automation.
- Private bytes measure committed private memory. Working set includes shared resident pages. They overlap. Samples cover the window-owning process 1.2 seconds after response, excluding separate GPU allocations and other processes. End-to-end system impact may differ.
- The mixed run launched Windows through `explorer.exe /n,"<folder>"`. The window belonged to a new process in every run. A separate series used `Shell.Application.Open` with freshly generated, equivalent folders. Each window then belonged to an existing process. Its before/after delta includes cache reuse and unrelated shell activity. It is not the total footprint of Explorer. Both methods include launch overhead. Neither measures switching tabs or pressing Win+E.
- Timing ranges include all five measured launches, even outliers. The two folder sizes are separate samples. Compare similar columns and allow for changing background activity.

## Repeat the test

Use an interactive Windows desktop and PowerShell 7.3+. Get the Windows binaries from [Veyndir 0.12.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.12.0), [Veyndir 0.11.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.11.0), [Blood Explorer](https://github.com/DhruvProgrammer/blood-explorer/releases/tag/v0.2.0), [Opah](https://github.com/regueiroangel/opah/releases/tag/v0.1.1) and [VeinExplorer](https://github.com/davidsmorais/vein/releases/tag/0.4.1). Use the GUI executable for Opah. The Blood Explorer release tag is v0.2.0 although its EXE metadata reports 0.1.0.

Close other copies of the test apps first. Avoid opening windows or interacting with them during the test. The script closes its standalone test processes, forcibly if they do not exit, and closes only verified new Explorer windows. Temporary profiles remain in the directory printed at completion.

```powershell
$apps = @{
  Veyndir = 'C:\Apps\Veyndir\Veyndir.exe'
  Baseline = 'C:\Apps\Veyndir110\Veyndir.exe'
  BloodExplorer = 'C:\Apps\blood-explorer.exe'
  Opah = 'C:\Apps\opah\opah.exe'
  VeinExplorer = 'C:\Apps\VeinExplorer.exe'
}
./scripts/compare.ps1 @apps -Out comparison-0.12.csv
./scripts/compare.ps1 @apps -ShellOnly -Out shell-0.12.csv
./scripts/compare.ps1 @apps -PairOnly -Rounds 10 -Out pair-0.12.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 25 -Out rapid-0.12.csv
./scripts/benchmark-large.ps1 -Veyndir $apps.Veyndir -Baseline $apps.Baseline -Out large-0.12.csv
./scripts/benchmark-large.ps1 -Veyndir $apps.Veyndir -Baseline $apps.Baseline -Rounds 15 -Out repeat-0.12.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Out gallery-0.12.csv
```

Use a new PowerShell session for each invocation if modifying the embedded C# probe. No third-party executables are redistributed here.
