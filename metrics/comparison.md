# Five Windows file managers compared

[Back to Veyndir](../README.md) · [Mixed runs](comparison-0.11.csv) · [Shared shell](shell-0.11.csv) · [Direct comparison](pair-0.11.csv) · [Thumbnails](#thumbnail-memory) · [Reproduce](#repeat-the-test)

## Responding window and memory

| App | Responding, 100 | Responding, 2,000 | Private MiB (100 / 2,000) | Working set MiB (100 / 2,000) |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.11.0** | 123.0 ms | 131.2 ms | 3.73 / 3.87 | 24.55 / 24.71 |
| Veyndir 0.10.1 | 120.7 ms | 138.9 ms | 3.75 / 3.85 | 24.55 / 24.70 |
| Blood Explorer v0.2.0 | 251.2 ms | 288.2 ms | 143.09 / 143.28 | 143.48 / 143.55 |
| Opah v0.1.1 | 258.3 ms | 277.3 ms | 133.50 / 140.98 | 94.82 / 95.56 |
| VeinExplorer 0.4.1 | 263.4 ms | 341.2 ms | 173.45 / 173.45 | 160.10 / 160.98 |
| Windows Explorer, new process | 652.5 ms | 642.0 ms | 177.04 / 175.66 | 255.28 / 257.14 |
| Windows Explorer, existing shell (memory delta) | 801.6 ms | 767.4 ms | +1.75 / +2.45 | +3.79 / +5.52 |

The first two columns after the app name are medians to a responding window in folders containing 100 and 2,000 files. Only the last row subtracts a memory baseline. Windows 11 build 26300, explorer.exe file version 10.0.26100.1421, Ryzen AI Max+ 395. Recorded 31 December 2026. Each series excludes one warm-up per folder. Decimal commas in the CSV files are quoted.

| App | Visible, 100 | Visible, 2,000 | Response range, 100 | Response range, 2,000 |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.11.0** | 74.3 ms | 75.6 ms | 116.3–241.4 ms | 115.0–183.7 ms |
| Veyndir 0.10.1 | 61.2 ms | 82.0 ms | 107.1–146.0 ms | 102.0–252.4 ms |
| Blood Explorer v0.2.0 | 200.3 ms | 237.8 ms | 242.2–416.9 ms | 255.5–491.8 ms |
| Opah v0.1.1 | 193.5 ms | 214.7 ms | 246.7–459.2 ms | 247.4–316.2 ms |
| VeinExplorer 0.4.1 | 250.4 ms | 321.7 ms | 224.1–306.6 ms | 237.6–878.4 ms |
| Windows Explorer, new process | 559.5 ms | 619.5 ms | 551.1–698.6 ms | 551.0–788.8 ms |
| Windows Explorer, existing shell (memory delta) | 635.3 ms | 650.8 ms | 770.4–1031.1 ms | 656.3–790.3 ms |

In the mixed five-round run, 0.11.0 answered 2.3 ms later at 100 files and 7.7 ms sooner at 2,000 files than 0.10.1. The private memory difference was −0.02 and +0.02 MiB respectively. Windows with an existing shell shows the incremental memory of opening a window. The other rows show total process sizes.

## Veyndir 0.10.1 and 0.11.0 head to head

Ten alternating warm launches per folder and executable. Medians average the central observations.

| Files | Visible, 0.10.1 → 0.11.0 | Responding, 0.10.1 → 0.11.0 | Private MiB, 0.10.1 → 0.11.0 |
| ---: | ---: | ---: | ---: |
| 100 | 111.40 → 105.65 ms | 171.10 → 169.40 ms | 3.715 → 3.720 |
| 2,000 | 82.25 → 113.20 ms | 156.20 → 183.75 ms | 3.880 → 3.890 |

A second series used 25 measured starts per executable and folder without waiting 1.2 seconds to sample memory. [Startup data](rapid-0.11.csv)

| Files | Visible, 0.10.1 → 0.11.0 | Responding, 0.10.1 → 0.11.0 |
| ---: | ---: | ---: |
| 100 | 92.9 → 86.1 ms | 151.3 → 137.9 ms |
| 2,000 | 79.6 → 83.6 ms | 132.1 → 130.6 ms |

With 25 warm starts per folder, median first response improved by 13.4 ms at 100 files and 1.5 ms at 2,000. In the ten-round run, 0.11.0 answered 1.7 ms sooner at 100 files and 27.55 ms later at 2,000. Private memory medians were 0.005 and 0.010 MiB higher respectively. Startup timing varied across runs. For 20,000 sequentially named files, median time to a complete list fell from 301.57 to 259.42 ms. Clearing the filter took 13.73 ms versus 59.68 ms.

The unsigned ZIP includes the measured executable from [Windows build 52970980734](https://github.com/kveikstudio/Veyndir/actions/runs/52970980734) and updated documentation and measurements. EXE SHA-256 `373b503d85f8bd61eb1a77710def3285134d0c498e50e196769d7f6c5f07cb89`. See [the Blood migration](../docs/Blood.md) and [the previous startup analysis](https://github.com/kveikstudio/Veyndir/blob/v0.10.1/metrics/comparison.md#where-the-startup-time-went).

## Large folder and regex filtering

[Five alternating runs per build](large-0.11.csv) after one warm-up each. The [large folder test](../scripts/benchmark-large.ps1) creates 20,000 empty TXT files in a temporary directory, waits until the list reports 20,000 entries, measures process memory after another 1.2 seconds, applies a regular expression and clears it. Each run must produce 1,000 matches and restore all 20,000 entries. The sequential, zero-padded names may already be in the requested order. Veyndir 0.11 checks adjacent entries using the active comparator and skips a redundant sort only when all entries are ordered. Mixed names and other sort keys may see smaller gains. Times include UI updates. A full count does not guarantee every pixel has been painted.

| Release | Full list | Private MiB | Working set MiB | Regex | Clear filter |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0.10.1 | 301.57 ms | 5.789 | 26.457 | 8.56 ms | 59.68 ms |
| 0.11.0 | 259.42 ms | 5.816 | 26.465 | 7.85 ms | 13.73 ms |

## Thumbnail memory

**Ctrl+G** switches views. **Ctrl+wheel** scales the gallery between 55% and 180%. In **Settings → Thumbnails** you can enable small photos in Details, turn off video, PDF or folder previews individually, disable the Windows cache lookup or disable zoom and reset its value. Only small photos in Details start disabled.

Windows cache hits reuse existing thumbnails. On misses, Windows image codecs handle photos, and a short-lived copy of Veyndir handles a local video or the first page of a local PDF (up to 16 MiB). Each such decode has a five-second timeout. Video duration appears when available. Folder covers inspect at most 64 entries directly inside each visible folder on a fixed drive and try up to two photos. This can add disk reads even if folder totals are disabled. Reparse points and offline placeholders retain icons. The image decoder skips files over 64 MiB, 64 megapixels or 65,535 pixels per side.

| Stage | Private MiB | Working set MiB |
| --- | ---: | ---: |
| Default details | 3.72 | 24.61 |
| Gallery, first screen | 6.36 | 29.03 |
| After scrolling through 144 JPEGs | 15.43 | 38.08 |
| Back to details after 5.4 seconds | 4.66 | 27.44 |

The image cache is allocated on demand. Up to 144 scaled images at 168 × 118 pixels and four bytes per pixel need at most 10.89 MiB of cached pixels. Leaving the gallery frees those buffers. Codecs, image lists, in-flight work and allocator overhead affect total memory, so the process can stay above its initial size. The worker exits after four idle seconds.

[Three runs](gallery-0.11.csv) with 144 synthetic 960 × 640 JPEGs each. The [gallery script](../scripts/benchmark-gallery.ps1) switches views, scrolls in steps of nine files, measures at fixed intervals and verifies the active view. These samples are medians, not peak memory or image decode latency.

The interactive release check also tested mixed thumbnails, gallery zoom and resetting the tile size.

**Earlier mixed media check (0.10.0).** One [interactive check](../scripts/test-thumbnails.ps1) used 12 synthetic JPEGs, a folder with two photos, a PDF and a three-second MP4. Private memory of the main process was 4.38 MiB with detail photos, 6.09 MiB in the gallery and 6.41 MiB at 140% zoom. The two successive decoder processes reached sampled private sizes of 15.50 and 50.05 MiB. Polling can miss higher peaks. These processes exit after decoding. Large videos and complex PDFs may use more.

The list control reported the view change in 13.0 ms and the new zoom spacing in 19.2 ms. A scroll request to item 15 returned in 0.8 ms. These are control responses from one run. Rendering continues asynchronously. In an earlier run some tiles still showed icons after 3.8 seconds. The screenshots allow 7.5 seconds for loading. Large uncached media folders can take longer. Zoom reuses existing pixels, so enlarged thumbnails may look soft.

To repeat, use a test folder with at least 15 entries, close other copies of the test executable and run `./scripts/test-thumbnails.ps1 -Exe $apps.Veyndir -Folder C:\Samples\Media -Output Trial`. The script temporarily changes two thumbnail preferences, restores them on exit and writes screenshots under `.build/Veyndir`. Review screenshots for private paths before sharing.

## Choosing by workflow

These are documented capabilities of the tested versions. Only the launch and memory numbers above come from this comparison test. Support for individual features depends on OS and configuration.

| App | Reasons to try it | Where to check the details |
| --- | --- | --- |
| Veyndir | Zoomable mixed-media tiles, cached folder sizes, quick path, temporary shelf, regex, color tags, duplicate finder, Space previews and optional Windows dialog helper | [0.11.0 guide](../docs/Handbuch.md) |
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

Use an interactive Windows desktop and PowerShell 7.3+. Get the Windows binaries from [Veyndir 0.11.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.11.0), [Veyndir 0.10.1](https://github.com/kveikstudio/Veyndir/releases/tag/v0.10.1), [Blood Explorer](https://github.com/DhruvProgrammer/blood-explorer/releases/tag/v0.2.0), [Opah](https://github.com/regueiroangel/opah/releases/tag/v0.1.1) and [VeinExplorer](https://github.com/davidsmorais/vein/releases/tag/0.4.1). Use the GUI executable for Opah. The Blood Explorer release tag is v0.2.0 although its EXE metadata reports 0.1.0.

Close other copies of the test apps first. Avoid opening windows or interacting with them during the test. The script closes its standalone test processes, forcibly if they do not exit, and closes only verified new Explorer windows. Temporary profiles remain in the directory printed at completion.

```powershell
$apps = @{
  Veyndir = 'C:\Apps\Veyndir\Veyndir.exe'
  Baseline = 'C:\Apps\Veyndir101\Veyndir.exe'
  BloodExplorer = 'C:\Apps\blood-explorer.exe'
  Opah = 'C:\Apps\opah\opah.exe'
  VeinExplorer = 'C:\Apps\VeinExplorer.exe'
}
./scripts/compare.ps1 @apps -Out comparison-0.11.csv
./scripts/compare.ps1 @apps -ShellOnly -Out shell-0.11.csv
./scripts/compare.ps1 @apps -PairOnly -Rounds 10 -Out pair-0.11.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 25 -Out rapid-0.11.csv
./scripts/benchmark-large.ps1 -Veyndir $apps.Veyndir -Baseline $apps.Baseline -Out large-0.11.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Out gallery-0.11.csv
```

Use a new PowerShell session for each invocation if modifying the embedded C# probe. No third-party executables are redistributed here.
