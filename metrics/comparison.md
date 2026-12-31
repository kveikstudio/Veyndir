# Five Windows file managers compared

[Back to Veyndir](../README.md) · [Mixed runs](comparison-0.13.csv) · [Shared shell](shell-0.13.csv) · [Direct comparison](pair-0.13.csv) · [Thumbnails](#thumbnail-memory) · [Reproduce](#repeat-the-test)

## Responding window and memory

| App | Responding, 100 | Responding, 2,000 | Private MiB (100 / 2,000) | Working set MiB (100 / 2,000) |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.13.0** | 68.9 ms | 68.5 ms | 3.54 / 3.71 | 22.59 / 22.70 |
| Veyndir 0.12.0 | 84.6 ms | 69.9 ms | 3.58 / 3.71 | 22.53 / 22.68 |
| Blood Explorer v0.2.0 | 160.4 ms | 164.2 ms | 141.34 / 142.80 | 143.30 / 143.54 |
| Opah v0.1.1 | 148.3 ms | 159.9 ms | 133.95 / 141.30 | 92.59 / 93.31 |
| VeinExplorer 0.4.1 | 135.0 ms | 123.9 ms | 173.26 / 174.15 | 159.98 / 160.59 |
| Windows Explorer, new process | 865.1 ms | 905.3 ms | 172.75 / 174.54 | 252.59 / 253.76 |
| Windows Explorer, existing shell (memory delta) | 417.9 ms | 504.2 ms | +1.70 / +1.68 | +4.53 / +3.20 |

The first two columns after the app name are medians to a responding window in folders containing 100 and 2,000 files. Only the last row subtracts a memory baseline. Windows 11 build 26300, explorer.exe file version 10.0.26100.1421, Ryzen AI Max+ 395. Recorded 31 December 2026. Each series excludes one warm-up per folder. Decimal commas in the CSV files are quoted.

| App | Visible, 100 | Visible, 2,000 | Response range, 100 | Response range, 2,000 |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.13.0** | 42.5 ms | 39.7 ms | 64.7–220.3 ms | 65.2–94.3 ms |
| Veyndir 0.12.0 | 52.9 ms | 44.0 ms | 67.4–513.0 ms | 60.4–528.6 ms |
| Blood Explorer v0.2.0 | 124.0 ms | 120.3 ms | 148.9–278.9 ms | 152.7–170.9 ms |
| Opah v0.1.1 | 107.8 ms | 121.5 ms | 140.9–173.1 ms | 154.5–385.4 ms |
| VeinExplorer 0.4.1 | 128.7 ms | 116.3 ms | 128.6–322.7 ms | 121.8–213.5 ms |
| Windows Explorer, new process | 783.9 ms | 819.1 ms | 447.2–1067.8 ms | 473.7–1118.6 ms |
| Windows Explorer, existing shell (memory delta) | 339.4 ms | 418.5 ms | 291.8–615.1 ms | 386.0–673.2 ms |

In the five-round comparison, 0.13.0 answered 15.7 ms sooner at 100 files and 1.4 ms sooner at 2,000 files than 0.12.0. Private memory fell by 0.04 MiB at 100 files and was unchanged at 2,000. The 25-round startup series below shows much smaller timing differences. The existing Windows shell row measures changes across the entire shared process. Other rows show total process sizes.

## Veyndir 0.12.0 and 0.13.0 head to head

Ten alternating warm launches per folder and executable. Medians average the central observations.

| Files | Visible, 0.12.0 → 0.13.0 | Responding, 0.12.0 → 0.13.0 | Private MiB, 0.12.0 → 0.13.0 |
| ---: | ---: | ---: | ---: |
| 100 | 36.80 → 39.95 ms | 64.60 → 65.90 ms | 3.570 → 3.540 |
| 2,000 | 39.55 → 38.90 ms | 64.60 → 64.15 ms | 3.705 → 3.700 |

A second series used 25 measured starts per executable and folder without waiting 1.2 seconds to sample memory. [Startup data](rapid-0.13.csv)

| Files | Visible, 0.12.0 → 0.13.0 | Responding, 0.12.0 → 0.13.0 |
| ---: | ---: | ---: |
| 100 | 35.7 → 36.0 ms | 59.6 → 60.0 ms |
| 2,000 | 35.6 → 35.7 ms | 59.7 → 59.4 ms |

In 25 warm starts per folder, the median response time changed by +0.4 ms at 100 files and −0.3 ms at 2,000 files. Private memory in the ten-round run changed by −0.030 and −0.005 MiB respectively. Listing 20,000 files took 134.94 ms versus 132.96 ms. Small differences within these ranges can reflect system load.

The unsigned ZIP includes the measured executable from [Windows build 53005267336](https://github.com/kveikstudio/Veyndir/actions/runs/53005267336) and updated documentation and measurements. EXE SHA-256 `5e2f7b4fd5e4871d0093d80c2b5372118a1c37e46f636fb4aa37d6b4cc87008f`. See [the Blood migration](../docs/Blood.md) and [the previous startup analysis](https://github.com/kveikstudio/Veyndir/blob/v0.10.1/metrics/comparison.md#where-the-startup-time-went).

## Large folder and regex filtering

[Fifteen alternating runs per build](large-0.13.csv) after one warm-up each. The [large folder test](../scripts/benchmark-large.ps1) creates 20,000 empty TXT files in a temporary directory, waits until the list reports 20,000 entries, measures process memory after another 1.2 seconds, applies a regular expression and clears it. Each run must produce 1,000 matches and restore all 20,000 entries. The sequential, zero-padded names may already be in the requested order. Since 0.11, Veyndir checks adjacent entries using the active comparator and skips a redundant sort only when all entries are ordered. Mixed names and other sort keys may see smaller gains. Times include UI updates. A full count does not guarantee every pixel has been painted.

| Release | Full list | Private MiB | Working set MiB | Regex | Clear filter |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0.12.0 | 132.96 ms | 5.652 | 24.438 | 5.04 ms | 7.21 ms |
| 0.13.0 | 134.94 ms | 5.637 | 24.469 | 4.91 ms | 7.87 ms |

## Thumbnail memory

**Ctrl+G** switches views. **Ctrl+wheel** scales the gallery between 55% and 180%. In **Settings → Thumbnails** you can enable small photos in Details, turn off video, PDF or folder previews individually, disable the Windows cache lookup or disable zoom and reset its value. Only small photos in Details start disabled.

Windows cache hits reuse existing thumbnails. On misses, Windows image codecs handle photos, and a short-lived copy of Veyndir handles a local video or the first page of a local PDF (up to 16 MiB). Each such decode has a five-second timeout. Video duration appears when available. Folder covers inspect at most 64 entries directly inside each visible folder on a fixed drive and try up to two photos. This can add disk reads even if folder totals are disabled. Reparse points and offline placeholders retain icons. The image decoder skips files over 64 MiB, 64 megapixels or 65,535 pixels per side.

| Stage | Private MiB | Working set MiB |
| --- | ---: | ---: |
| Default details | 3.56 | 22.62 |
| Gallery, first screen | 6.19 | 27.02 |
| After scrolling through 144 JPEGs | 15.28 | 36.16 |
| Back to details after 5.4 seconds | 4.32 | 25.52 |

The image cache is allocated on demand. Up to 144 scaled images at 168 × 118 pixels and four bytes per pixel need at most 10.89 MiB of cached pixels. Leaving the gallery frees those buffers. Codecs, image lists, in-flight work and allocator overhead affect total memory, so the process can stay above its initial size. The worker exits after four idle seconds.

[Three runs](gallery-0.13.csv) with 144 synthetic 960 × 640 JPEGs each. The [gallery script](../scripts/benchmark-gallery.ps1) switches views, scrolls in steps of nine files, measures at fixed intervals and verifies the active view. These samples are medians, not peak memory or image decode latency.

The 0.11.0 interactive release check also tested mixed thumbnails, gallery zoom and resetting the tile size.

**Earlier mixed media check (0.10.0).** One [interactive check](../scripts/test-thumbnails.ps1) used 12 synthetic JPEGs, a folder with two photos, a PDF and a three-second MP4. Private memory of the main process was 4.38 MiB with detail photos, 6.09 MiB in the gallery and 6.41 MiB at 140% zoom. The two successive decoder processes reached sampled private sizes of 15.50 and 50.05 MiB. Polling can miss higher peaks. These processes exit after decoding. Large videos and complex PDFs may use more.

The list control reported the view change in 13.0 ms and the new zoom spacing in 19.2 ms. A scroll request to item 15 returned in 0.8 ms. These are control responses from one run. Rendering continues asynchronously. In an earlier run some tiles still showed icons after 3.8 seconds. The screenshots allow 7.5 seconds for loading. Large uncached media folders can take longer. Zoom reuses existing pixels, so enlarged thumbnails may look soft.

To repeat, use a test folder with at least 15 entries, close other copies of the test executable and run `./scripts/test-thumbnails.ps1 -Exe $apps.Veyndir -Folder C:\Samples\Media -Output Trial`. The script temporarily changes two thumbnail preferences, restores them on exit and writes screenshots under `.build/Veyndir`. Review screenshots for private paths before sharing.

## Choosing by workflow

These are documented capabilities of the tested versions. Only the launch and memory numbers above come from this comparison test. Support for individual features depends on OS and configuration.

| App | Reasons to try it | Where to check the details |
| --- | --- | --- |
| Veyndir | Zoomable mixed-media tiles, cached folder sizes, quick path, temporary shelf, regex, color tags, duplicate finder, Space previews and optional Windows dialog helper | [0.13.0 guide](../docs/Handbuch.md) |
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

Use an interactive Windows desktop and PowerShell 7.3+. Get the Windows binaries from [Veyndir 0.13.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.13.0), [Veyndir 0.12.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.12.0), [Blood Explorer](https://github.com/DhruvProgrammer/blood-explorer/releases/tag/v0.2.0), [Opah](https://github.com/regueiroangel/opah/releases/tag/v0.1.1) and [VeinExplorer](https://github.com/davidsmorais/vein/releases/tag/0.4.1). Use the GUI executable for Opah. The Blood Explorer release tag is v0.2.0 although its EXE metadata reports 0.1.0.

Close other copies of the test apps first. Avoid opening windows or interacting with them during the test. The script closes its standalone test processes, forcibly if they do not exit, and closes only verified new Explorer windows. Temporary profiles remain in the directory printed at completion.

```powershell
$apps = @{
  Veyndir = 'C:\Apps\Veyndir\Veyndir.exe'
  Baseline = 'C:\Apps\Veyndir120\Veyndir.exe'
  BloodExplorer = 'C:\Apps\blood-explorer.exe'
  Opah = 'C:\Apps\opah\opah.exe'
  VeinExplorer = 'C:\Apps\VeinExplorer.exe'
}
./scripts/compare.ps1 @apps -Out comparison-0.13.csv
./scripts/compare.ps1 @apps -ShellOnly -Out shell-0.13.csv
./scripts/compare.ps1 @apps -PairOnly -Rounds 10 -Out pair-0.13.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 25 -Out rapid-0.13.csv
./scripts/benchmark-large.ps1 -Veyndir $apps.Veyndir -Baseline $apps.Baseline -Rounds 15 -Out large-0.13.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Out gallery-0.13.csv
```

Use a new PowerShell session for each invocation if modifying the embedded C# probe. No third-party executables are redistributed here.
