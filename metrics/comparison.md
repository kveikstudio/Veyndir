# Five Windows file managers compared

[Back to Veyndir](../README.md) · [Mixed runs](comparison-0.17.csv) · [Shared shell](shell-0.17.csv) · [Direct comparison](pair-0.17.csv) · [Thumbnails](#thumbnail-memory) · [Reproduce](#repeat-the-test)

## Responding window and memory

| App | Responding, 100 | Responding, 2,000 | Private MiB (100 / 2,000) | Working set MiB (100 / 2,000) |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.17.0** | 55.1 ms | 55.8 ms | 3.59 / 3.69 | 22.61 / 22.73 |
| Veyndir 0.16.0 | 54.2 ms | 59.8 ms | 3.59 / 3.68 | 22.57 / 22.73 |
| Blood Explorer v0.2.0 | 135.4 ms | 133.8 ms | 142.66 / 143.15 | 143.27 / 143.50 |
| Opah v0.1.1 | 132.1 ms | 134.2 ms | 132.96 / 140.88 | 92.58 / 93.32 |
| VeinExplorer 0.4.1 | 112.8 ms | 114.2 ms | 173.05 / 173.52 | 160.00 / 160.44 |
| Windows Explorer, new process | 762.3 ms | 769.2 ms | 174.61 / 174.67 | 249.81 / 251.71 |
| Windows Explorer, existing shell (memory delta) | 334.1 ms | 338.7 ms | +1.61 / +1.60 | +2.12 / +2.01 |

The first two columns after the app name are medians to a responding window in folders containing 100 and 2,000 files. Only the last row subtracts a memory baseline. Windows 11 build 26300, explorer.exe file version 10.0.26100.1421, Ryzen AI Max+ 395. Recorded 31 December 2026. Each series excludes one warm-up per folder. Decimal commas in the CSV files are quoted. Background CPU load varied during this session. Use measurements from the same series when comparing builds.

| App | Visible, 100 | Visible, 2,000 | Response range, 100 | Response range, 2,000 |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.17.0** | 36.3 ms | 35.6 ms | 53.4–65.1 ms | 54.4–59.2 ms |
| Veyndir 0.16.0 | 35.6 ms | 35.7 ms | 52.7–56.3 ms | 55.9–67.0 ms |
| Blood Explorer v0.2.0 | 104.1 ms | 99.4 ms | 132.7–141.1 ms | 130.2–140.3 ms |
| Opah v0.1.1 | 99.4 ms | 99.3 ms | 130.2–134.2 ms | 129.4–135.0 ms |
| VeinExplorer 0.4.1 | 104.1 ms | 107.1 ms | 109.1–116.0 ms | 110.5–196.9 ms |
| Windows Explorer, new process | 676.6 ms | 688.0 ms | 756.5–787.1 ms | 763.0–810.2 ms |
| Windows Explorer, existing shell (memory delta) | 277.6 ms | 279.5 ms | 330.4–342.5 ms | 329.9–357.8 ms |

Only the existing Windows shell row measures changes across a shared process. Other rows show total process sizes. Use the longer paired series below to compare the two Veyndir builds.

## Veyndir 0.16.0 and 0.17.0 head to head

Ten alternating warm launches per folder and executable. Medians average the central observations.

| Files | Visible, 0.16.0 → 0.17.0 | Responding, 0.16.0 → 0.17.0 | Private MiB, 0.16.0 → 0.17.0 |
| ---: | ---: | ---: | ---: |
| 100 | 37.70 → 35.90 ms | 54.85 → 55.60 ms | 3.560 → 3.585 |
| 2,000 | 35.85 → 35.75 ms | 58.60 → 57.50 ms | 3.695 → 3.715 |

A second series used 25 measured starts per executable and folder without waiting 1.2 seconds to sample memory. [Startup data](rapid-0.17.csv)

| Files | Visible, 0.16.0 → 0.17.0 | Responding, 0.16.0 → 0.17.0 |
| ---: | ---: | ---: |
| 100 | 35.5 → 35.3 ms | 51.9 → 51.6 ms |
| 2,000 | 35.5 → 34.9 ms | 53.7 → 52.5 ms |

In 25 warm starts per folder, median response time changed by −0.3 ms at 100 files and −1.2 ms at 2,000 files. Private memory in the ten-round run changed by +0.025 and +0.020 MiB respectively. Listing 20,000 files took 132.20 ms versus 132.55 ms. Small differences can reflect system load.

**Within-round differences.** Subtracting the previous build's response time from the new build's in each of 25 rounds gave a median of +0.3 ms for 100 files and −1.1 ms for 2,000 files. The middle half of the differences ranged from −1.1 to +1.0 ms and −3.2 to +1.3 ms respectively. The new build responded sooner in 11 and 15 rounds, with a tie in each series. Paired differences can have a different median from the difference between the two separate medians. These samples do not establish a consistent launch speed improvement.

In the memory series, the new build used more private memory in 7 of 10 rounds at 100 files and 8 of 10 at 2,000 files. Median within-round differences were +0.015 and +0.030 MiB. At 20,000 files the median paired difference was −0.008 MiB for private memory and +0.94 ms for listing time.

The unsigned ZIP includes the measured executable from [Windows build 53020841469](https://github.com/kveikstudio/Veyndir/actions/runs/53020841469) and updated documentation and measurements. EXE SHA-256 `c015d2f1e396227ce98c1f0cfa05427a10a73441d37ea32d14a2de514ebd4e4f`. See [the Blood migration](../docs/Blood.md) and [the previous startup analysis](https://github.com/kveikstudio/Veyndir/blob/v0.10.1/metrics/comparison.md#where-the-startup-time-went).

## Large folder and regex filtering

[Fifteen alternating runs per build](large-0.17.csv) after one warm-up each. The [large folder test](../scripts/benchmark-large.ps1) creates 20,000 empty TXT files in a temporary directory, waits until the list reports 20,000 entries, measures process memory after another 1.2 seconds, applies a regular expression and clears it. Each run must produce 1,000 matches and restore all 20,000 entries. The sequential, zero-padded names may already be in the requested order. Since 0.11, Veyndir checks adjacent entries using the active comparator and skips a redundant sort only when all entries are ordered. Mixed names and other sort keys may see smaller gains. Times include UI updates. A full count does not guarantee every pixel has been painted.

| Release | Full list | Private MiB | Working set MiB | Regex | Clear filter |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0.16.0 | 132.55 ms | 5.637 | 24.500 | 4.91 ms | 7.30 ms |
| 0.17.0 | 132.20 ms | 5.633 | 24.500 | 4.88 ms | 7.39 ms |

## Thumbnail memory

**Ctrl+G** switches views. **Ctrl+wheel** scales the gallery between 55% and 180%. In **Settings → Thumbnails** you can enable small photos in Details, turn off video, PDF or folder previews individually, disable the Windows cache lookup or disable zoom and reset its value. Only small photos in Details start disabled.

Windows cache hits reuse existing thumbnails. On misses, Windows image codecs handle photos, and a short-lived copy of Veyndir handles a local video or the first page of a local PDF (up to 16 MiB). Each such decode has a five-second timeout. Video duration appears when available. Folder covers inspect at most 64 entries directly inside each visible folder on a fixed drive and try up to two photos. This can add disk reads even if folder totals are disabled. Reparse points and offline placeholders retain icons. The image decoder skips files over 64 MiB, 64 megapixels or 65,535 pixels per side.

| Stage | Private MiB | Working set MiB |
| --- | ---: | ---: |
| Default details | 3.53 | 22.57 |
| Gallery, first screen | 6.13 | 26.97 |
| After scrolling through 144 JPEGs | 15.16 | 35.98 |
| Back to details after 5.4 seconds | 4.74 | 25.34 |

For a separate retention check, each build switched between the gallery and Details five times within one process. Samples show private MiB 5.4 seconds after returning to Details. Both builds ran back to back on the same PC.

| Build | Cycle 1 | Cycle 2 | Cycle 3 | Cycle 4 | Cycle 5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| [0.16.0](previous-cycles-0.17.csv) | 4.34 | 6.41 | 5.14 | 5.34 | 4.21 |
| [0.17.0](cycles-0.17.csv) | 4.40 | 6.38 | 4.90 | 4.41 | 4.34 |

The five-cycle median was 5.14 MiB in 0.16.0 and 4.41 MiB in 0.17.0. These measurements share one process per version. Five cycles cannot establish a trend or rule out a leak. [Previous measurements](https://github.com/kveikstudio/Veyndir/blob/b2a331a/metrics/comparison.md#thumbnail-memory) also illustrate run-to-run variation.

The image cache is allocated on demand. Up to 144 scaled images at 168 × 118 pixels and four bytes per pixel need at most 10.89 MiB of cached pixels. Leaving the gallery frees those buffers. Codecs, image lists, in-flight work and allocator overhead affect total memory, so the process can stay above its initial size. The worker exits after four idle seconds.

[Three runs](gallery-0.17.csv) with 144 synthetic 960 × 640 JPEGs each. The [gallery script](../scripts/benchmark-gallery.ps1) switches views, scrolls in steps of nine files, measures at fixed intervals and verifies the active view. These samples are medians, not peak memory or image decode latency.

The 0.11.0 interactive release check also tested mixed thumbnails, gallery zoom and resetting the tile size.

**Earlier mixed media check (0.10.0).** One [interactive check](../scripts/test-thumbnails.ps1) used 12 synthetic JPEGs, a folder with two photos, a PDF and a three-second MP4. Private memory of the main process was 4.38 MiB with detail photos, 6.09 MiB in the gallery and 6.41 MiB at 140% zoom. The two successive decoder processes reached sampled private sizes of 15.50 and 50.05 MiB. Polling can miss higher peaks. These processes exit after decoding. Large videos and complex PDFs may use more.

The list control reported the view change in 13.0 ms and the new zoom spacing in 19.2 ms. A scroll request to item 15 returned in 0.8 ms. These are control responses from one run. Rendering continues asynchronously. In an earlier run some tiles still showed icons after 3.8 seconds. The screenshots allow 7.5 seconds for loading. Large uncached media folders can take longer. Zoom reuses existing pixels, so enlarged thumbnails may look soft.

To repeat, use a test folder with at least 15 entries, close other copies of the test executable and run `./scripts/test-thumbnails.ps1 -Exe $apps.Veyndir -Folder C:\Samples\Media -Output Trial`. The script temporarily changes two thumbnail preferences, restores them on exit and writes screenshots under `.build/Veyndir`. Review screenshots for private paths before sharing.

## Choosing by workflow

These are documented capabilities of the tested versions. Only the launch and memory numbers above come from this comparison test. Support for individual features depends on OS and configuration.

| App | Reasons to try it | Where to check the details |
| --- | --- | --- |
| Veyndir | Zoomable mixed-media tiles, cached folder sizes, quick path, temporary shelf, regex, color tags, duplicate finder, Space previews and optional Windows dialog helper | [0.17.0 guide](../docs/Handbuch.md) |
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

Use an interactive Windows desktop and PowerShell 7.3+. Get the Windows binaries from [Veyndir 0.17.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.17.0), [Veyndir 0.16.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.16.0), [Blood Explorer](https://github.com/DhruvProgrammer/blood-explorer/releases/tag/v0.2.0), [Opah](https://github.com/regueiroangel/opah/releases/tag/v0.1.1) and [VeinExplorer](https://github.com/davidsmorais/vein/releases/tag/0.4.1). Use the GUI executable for Opah. The Blood Explorer release tag is v0.2.0 although its EXE metadata reports 0.1.0.

Close other copies of the test apps first. Avoid opening windows or interacting with them during the test. The script closes its standalone test processes, forcibly if they do not exit, and closes only verified new Explorer windows. Temporary profiles remain in the directory printed at completion.

```powershell
$apps = @{
  Veyndir = 'C:\Apps\Veyndir\Veyndir.exe'
  Baseline = 'C:\Apps\Veyndir160\Veyndir.exe'
  BloodExplorer = 'C:\Apps\blood-explorer.exe'
  Opah = 'C:\Apps\opah\opah.exe'
  VeinExplorer = 'C:\Apps\VeinExplorer.exe'
}
./scripts/compare.ps1 @apps -Out comparison-0.17.csv
./scripts/compare.ps1 @apps -ShellOnly -Out shell-0.17.csv
./scripts/compare.ps1 @apps -PairOnly -Rounds 10 -Out pair-0.17.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 25 -Out rapid-0.17.csv
./scripts/benchmark-large.ps1 -Veyndir $apps.Veyndir -Baseline $apps.Baseline -Rounds 15 -Out large-0.17.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Out gallery-0.17.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Baseline -Rounds 1 -Cycles 5 -Out previous-cycles-0.17.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Rounds 1 -Cycles 5 -Out cycles-0.17.csv
```

Use a new PowerShell session for each invocation if modifying the embedded C# probe. No third-party executables are redistributed here.
