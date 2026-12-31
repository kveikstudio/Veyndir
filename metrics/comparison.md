# Five Windows file managers compared

[Back to Veyndir](../README.md) · [Mixed runs](comparison-0.14.csv) · [Shared shell](shell-0.14.csv) · [Direct comparison](pair-0.14.csv) · [Thumbnails](#thumbnail-memory) · [Reproduce](#repeat-the-test)

## Responding window and memory

| App | Responding, 100 | Responding, 2,000 | Private MiB (100 / 2,000) | Working set MiB (100 / 2,000) |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.14.0** | 54.7 ms | 60.2 ms | 3.59 / 3.71 | 22.57 / 22.70 |
| Veyndir 0.13.0 | 54.8 ms | 56.3 ms | 3.55 / 3.68 | 22.55 / 22.70 |
| Blood Explorer v0.2.0 | 128.7 ms | 131.6 ms | 142.83 / 142.94 | 143.27 / 143.57 |
| Opah v0.1.1 | 128.1 ms | 130.3 ms | 133.82 / 141.96 | 92.63 / 93.24 |
| VeinExplorer 0.4.1 | 107.8 ms | 105.9 ms | 172.92 / 173.83 | 160.07 / 160.70 |
| Windows Explorer, new process | 706.4 ms | 717.8 ms | 174.25 / 173.77 | 253.01 / 252.54 |
| Windows Explorer, existing shell (memory delta) | 325.7 ms | 333.7 ms | +1.61 / +1.60 | +2.41 / +2.05 |

The first two columns after the app name are medians to a responding window in folders containing 100 and 2,000 files. Only the last row subtracts a memory baseline. Windows 11 build 26300, explorer.exe file version 10.0.26100.1421, Ryzen AI Max+ 395. Recorded 31 December 2026. Each series excludes one warm-up per folder. Decimal commas in the CSV files are quoted.

| App | Visible, 100 | Visible, 2,000 | Response range, 100 | Response range, 2,000 |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.14.0** | 35.2 ms | 35.2 ms | 53.1–55.6 ms | 57.9–61.0 ms |
| Veyndir 0.13.0 | 35.7 ms | 35.5 ms | 52.0–58.4 ms | 53.3–60.8 ms |
| Blood Explorer v0.2.0 | 96.1 ms | 100.4 ms | 126.1–129.9 ms | 126.1–132.2 ms |
| Opah v0.1.1 | 95.3 ms | 96.3 ms | 124.5–130.7 ms | 127.8–133.0 ms |
| VeinExplorer 0.4.1 | 100.1 ms | 100.2 ms | 106.2–108.8 ms | 105.2–110.1 ms |
| Windows Explorer, new process | 636.9 ms | 645.7 ms | 704.1–708.7 ms | 709.1–734.8 ms |
| Windows Explorer, existing shell (memory delta) | 267.1 ms | 270.8 ms | 322.3–334.2 ms | 329.1–344.2 ms |

In the five-round comparison, 0.14.0 answered 0.1 ms sooner at 100 files and 3.9 ms later at 2,000 files than 0.13.0. Private memory rose by 0.04 and 0.03 MiB respectively. The 25-round startup series below shows smaller absolute response differences at 2,000 files. Only the existing Windows shell row measures changes across a shared process. Other rows show total process sizes.

## Veyndir 0.13.0 and 0.14.0 head to head

Ten alternating warm launches per folder and executable. Medians average the central observations.

| Files | Visible, 0.13.0 → 0.14.0 | Responding, 0.13.0 → 0.14.0 | Private MiB, 0.13.0 → 0.14.0 |
| ---: | ---: | ---: | ---: |
| 100 | 35.70 → 35.70 ms | 59.75 → 59.05 ms | 3.565 → 3.585 |
| 2,000 | 35.50 → 36.10 ms | 60.30 → 61.15 ms | 3.720 → 3.715 |

A second series used 25 measured starts per executable and folder without waiting 1.2 seconds to sample memory. [Startup data](rapid-0.14.csv)

| Files | Visible, 0.13.0 → 0.14.0 | Responding, 0.13.0 → 0.14.0 |
| ---: | ---: | ---: |
| 100 | 35.5 → 35.3 ms | 56.8 → 54.9 ms |
| 2,000 | 35.6 → 35.5 ms | 59.3 → 60.2 ms |

In 25 warm starts per folder, the median response time changed by −1.9 ms at 100 files and +0.9 ms at 2,000 files. Private memory in the ten-round run changed by +0.020 and −0.005 MiB respectively. Listing 20,000 files took 129.30 ms versus 131.98 ms. Small differences within these ranges can reflect system load.

The unsigned ZIP includes the measured executable from [Windows build 53008017097](https://github.com/kveikstudio/Veyndir/actions/runs/53008017097) and updated documentation and measurements. EXE SHA-256 `35470fedf41c5c8c963f8a8cbb3b1d90591b49f3df8595e1895641013c036bf7`. See [the Blood migration](../docs/Blood.md) and [the previous startup analysis](https://github.com/kveikstudio/Veyndir/blob/v0.10.1/metrics/comparison.md#where-the-startup-time-went).

## Large folder and regex filtering

[Fifteen alternating runs per build](large-0.14.csv) after one warm-up each. The [large folder test](../scripts/benchmark-large.ps1) creates 20,000 empty TXT files in a temporary directory, waits until the list reports 20,000 entries, measures process memory after another 1.2 seconds, applies a regular expression and clears it. Each run must produce 1,000 matches and restore all 20,000 entries. The sequential, zero-padded names may already be in the requested order. Since 0.11, Veyndir checks adjacent entries using the active comparator and skips a redundant sort only when all entries are ordered. Mixed names and other sort keys may see smaller gains. Times include UI updates. A full count does not guarantee every pixel has been painted.

| Release | Full list | Private MiB | Working set MiB | Regex | Clear filter |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0.13.0 | 131.98 ms | 5.629 | 24.457 | 4.72 ms | 7.16 ms |
| 0.14.0 | 129.30 ms | 5.641 | 24.434 | 4.65 ms | 7.10 ms |

## Thumbnail memory

**Ctrl+G** switches views. **Ctrl+wheel** scales the gallery between 55% and 180%. In **Settings → Thumbnails** you can enable small photos in Details, turn off video, PDF or folder previews individually, disable the Windows cache lookup or disable zoom and reset its value. Only small photos in Details start disabled.

Windows cache hits reuse existing thumbnails. On misses, Windows image codecs handle photos, and a short-lived copy of Veyndir handles a local video or the first page of a local PDF (up to 16 MiB). Each such decode has a five-second timeout. Video duration appears when available. Folder covers inspect at most 64 entries directly inside each visible folder on a fixed drive and try up to two photos. This can add disk reads even if folder totals are disabled. Reparse points and offline placeholders retain icons. The image decoder skips files over 64 MiB, 64 megapixels or 65,535 pixels per side.

| Stage | Private MiB | Working set MiB |
| --- | ---: | ---: |
| Default details | 3.57 | 22.57 |
| Gallery, first screen | 6.12 | 26.93 |
| After scrolling through 144 JPEGs | 15.20 | 35.99 |
| Back to details after 5.4 seconds | 5.57 | 25.45 |

The 0.13.0 median back in Details was 4.32 MiB across three fresh processes. To check for accumulation, we also repeated the same cycle five times within one process per build. Each sample below measures private MiB 5.4 seconds after returning to Details.

| Build | Cycle 1 | Cycle 2 | Cycle 3 | Cycle 4 | Cycle 5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| [0.13.0](cycles-0.13.csv) | 4.81 | 4.41 | 5.12 | 4.34 | 4.21 |
| [0.14.0](cycles-0.14.csv) | 5.46 | 5.12 | 5.36 | 4.52 | 4.82 |

The new build retained more private memory in these samples. Neither series increased monotonically. Five cycles cannot rule out a longer-term leak.

The image cache is allocated on demand. Up to 144 scaled images at 168 × 118 pixels and four bytes per pixel need at most 10.89 MiB of cached pixels. Leaving the gallery frees those buffers. Codecs, image lists, in-flight work and allocator overhead affect total memory, so the process can stay above its initial size. The worker exits after four idle seconds.

[Three runs](gallery-0.14.csv) with 144 synthetic 960 × 640 JPEGs each. The [gallery script](../scripts/benchmark-gallery.ps1) switches views, scrolls in steps of nine files, measures at fixed intervals and verifies the active view. These samples are medians, not peak memory or image decode latency.

The 0.11.0 interactive release check also tested mixed thumbnails, gallery zoom and resetting the tile size.

**Earlier mixed media check (0.10.0).** One [interactive check](../scripts/test-thumbnails.ps1) used 12 synthetic JPEGs, a folder with two photos, a PDF and a three-second MP4. Private memory of the main process was 4.38 MiB with detail photos, 6.09 MiB in the gallery and 6.41 MiB at 140% zoom. The two successive decoder processes reached sampled private sizes of 15.50 and 50.05 MiB. Polling can miss higher peaks. These processes exit after decoding. Large videos and complex PDFs may use more.

The list control reported the view change in 13.0 ms and the new zoom spacing in 19.2 ms. A scroll request to item 15 returned in 0.8 ms. These are control responses from one run. Rendering continues asynchronously. In an earlier run some tiles still showed icons after 3.8 seconds. The screenshots allow 7.5 seconds for loading. Large uncached media folders can take longer. Zoom reuses existing pixels, so enlarged thumbnails may look soft.

To repeat, use a test folder with at least 15 entries, close other copies of the test executable and run `./scripts/test-thumbnails.ps1 -Exe $apps.Veyndir -Folder C:\Samples\Media -Output Trial`. The script temporarily changes two thumbnail preferences, restores them on exit and writes screenshots under `.build/Veyndir`. Review screenshots for private paths before sharing.

## Choosing by workflow

These are documented capabilities of the tested versions. Only the launch and memory numbers above come from this comparison test. Support for individual features depends on OS and configuration.

| App | Reasons to try it | Where to check the details |
| --- | --- | --- |
| Veyndir | Zoomable mixed-media tiles, cached folder sizes, quick path, temporary shelf, regex, color tags, duplicate finder, Space previews and optional Windows dialog helper | [0.14.0 guide](../docs/Handbuch.md) |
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

Use an interactive Windows desktop and PowerShell 7.3+. Get the Windows binaries from [Veyndir 0.14.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.14.0), [Veyndir 0.13.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.13.0), [Blood Explorer](https://github.com/DhruvProgrammer/blood-explorer/releases/tag/v0.2.0), [Opah](https://github.com/regueiroangel/opah/releases/tag/v0.1.1) and [VeinExplorer](https://github.com/davidsmorais/vein/releases/tag/0.4.1). Use the GUI executable for Opah. The Blood Explorer release tag is v0.2.0 although its EXE metadata reports 0.1.0.

Close other copies of the test apps first. Avoid opening windows or interacting with them during the test. The script closes its standalone test processes, forcibly if they do not exit, and closes only verified new Explorer windows. Temporary profiles remain in the directory printed at completion.

```powershell
$apps = @{
  Veyndir = 'C:\Apps\Veyndir\Veyndir.exe'
  Baseline = 'C:\Apps\Veyndir130\Veyndir.exe'
  BloodExplorer = 'C:\Apps\blood-explorer.exe'
  Opah = 'C:\Apps\opah\opah.exe'
  VeinExplorer = 'C:\Apps\VeinExplorer.exe'
}
./scripts/compare.ps1 @apps -Out comparison-0.14.csv
./scripts/compare.ps1 @apps -ShellOnly -Out shell-0.14.csv
./scripts/compare.ps1 @apps -PairOnly -Rounds 10 -Out pair-0.14.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 25 -Out rapid-0.14.csv
./scripts/benchmark-large.ps1 -Veyndir $apps.Veyndir -Baseline $apps.Baseline -Rounds 15 -Out large-0.14.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Out gallery-0.14.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Baseline -Rounds 1 -Cycles 5 -Out cycles-0.13.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Rounds 1 -Cycles 5 -Out cycles-0.14.csv
```

Use a new PowerShell session for each invocation if modifying the embedded C# probe. No third-party executables are redistributed here.
