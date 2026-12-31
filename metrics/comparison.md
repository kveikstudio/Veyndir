# Five Windows file managers compared

[Back to Veyndir](../README.md) · [Mixed runs](comparison-0.10.1.csv) · [Shared shell](shell-0.10.1.csv) · [Direct comparison](pair-0.10.1.csv) · [Thumbnails](#thumbnail-memory) · [Reproduce](#repeat-the-test)

## Responding window and memory

| App | Responding, 100 | Responding, 2,000 | Private MiB (100 / 2,000) | Working set MiB (100 / 2,000) |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.10.1** | 151.8 ms | 134.7 ms | 3.70 / 3.88 | 24.56 / 24.73 |
| Veyndir 0.10.0 | 145.8 ms | 166.8 ms | 3.75 / 3.90 | 24.61 / 24.76 |
| Blood Explorer v0.2.0 | 362.2 ms | 267.3 ms | 142.75 / 143.43 | 143.21 / 143.60 |
| Opah v0.1.1 | 306.7 ms | 471.9 ms | 132.98 / 140.98 | 94.68 / 95.28 |
| VeinExplorer 0.4.1 | 297.0 ms | 217.3 ms | 172.94 / 174.74 | 160.07 / 160.66 |
| Windows Explorer, new process | 1244.9 ms | 1496.2 ms | 181.06 / 182.25 | 255.18 / 258.38 |
| Windows Explorer, existing shell (memory delta) | 709.3 ms | 1178.4 ms | +2.86 / +1.38 | +7.41 / +2.86 |

The first two columns after the app name are medians to a responding window in folders containing 100 and 2,000 files. Only the last row subtracts a memory baseline. Windows 11 build 26300, explorer.exe file version 10.0.26100.1421, Ryzen AI Max+ 395. Recorded 31 December 2026. Each series excludes one warm-up per folder. Decimal commas in the CSV files are quoted.

| App | Visible, 100 | Visible, 2,000 | Response range, 100 | Response range, 2,000 |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.10.1** | 111.1 ms | 78.0 ms | 115.2–878.0 ms | 67.9–156.4 ms |
| Veyndir 0.10.0 | 93.5 ms | 114.3 ms | 107.3–245.8 ms | 160.4–236.2 ms |
| Blood Explorer v0.2.0 | 305.7 ms | 206.3 ms | 259.2–494.9 ms | 185.8–323.9 ms |
| Opah v0.1.1 | 231.2 ms | 284.9 ms | 284.0–453.1 ms | 293.4–3164.1 ms |
| VeinExplorer 0.4.1 | 211.5 ms | 197.3 ms | 216.6–1562.7 ms | 203.0–608.5 ms |
| Windows Explorer, new process | 1156.8 ms | 1383.6 ms | 767.5–2237.0 ms | 620.9–1631.6 ms |
| Windows Explorer, existing shell (memory delta) | 642.1 ms | 866.3 ms | 411.4–957.0 ms | 260.9–1317.6 ms |

In this five-round comparison, 0.10.1 used 0.05 and 0.02 MiB less private memory than 0.10.0. Median response was 6.0 ms slower with 100 entries and 32.1 ms faster with 2,000. Some launches took several times the median on this machine. The table retains these outliers. Compare versions within a series because system load changed between tests.

## Veyndir 0.10.0 and 0.10.1 head to head

Ten alternating warm launches per folder and executable. Medians average the central observations.

| Files | Visible, 0.10.0 → 0.10.1 | Responding, 0.10.0 → 0.10.1 | Private MiB, 0.10.0 → 0.10.1 |
| ---: | ---: | ---: | ---: |
| 100 | 58.75 → 71.60 ms | 90.05 → 125.05 ms | 3.640 → 3.695 |
| 2,000 | 65.75 → 64.10 ms | 109.15 → 101.25 ms | 3.880 → 3.850 |

A second series used 25 measured starts per executable and folder without waiting 1.2 seconds to sample memory. [Startup data](rapid-0.10.1.csv)

| Files | Visible, 0.10.0 → 0.10.1 | Responding, 0.10.0 → 0.10.1 |
| ---: | ---: | ---: |
| 100 | 91.4 → 66.5 ms | 138.9 → 119.9 ms |
| 2,000 | 87.8 → 69.3 ms | 137.2 → 130.7 ms |

In the 25-round startup test, median time to first response fell by 19.0 ms with 100 files and 6.5 ms with 2,000. The window appeared earlier in 47 of 50 matched pairs. The ten-round run was mixed. At 100 files the response was 35.0 ms slower and median private memory 0.055 MiB higher. At 2,000 files response improved by 7.9 ms and private memory fell by 0.030 MiB. Comparing each launch with its same-round counterpart gave median private memory differences of −0.025 and −0.020 MiB, respectively. The data show no consistent memory increase.

The unsigned ZIP includes the measured executable from [Windows build 52966388027](https://github.com/kveikstudio/Veyndir/actions/runs/52966388027) and updated documentation and measurements. EXE SHA-256 `833f780b4bc86a80d4cf934f82a6fd98121f3402e55c105700ee0c062fd7c043`.

## Where the startup time went

The [previous comparison](https://github.com/kveikstudio/Veyndir/blob/v0.10.0/metrics/comparison.md) found an extra 10.5–14 ms to first response in 0.10.0. In [local diagnostic builds](startup-phases.csv) of 0.9.0 and 0.10.0 we timed ten alternating starts per version with 100 empty files after a warm-up (pass 0). QueryPerformanceCounter timestamps were collected in memory from entry to lx_start through entry to lx_event. The CSV omits absolute timestamps. BeforeUiMs includes process launch. Diagnostic builds and release runs are separate experiments.

In 0.10.0 the new child-mode check took a median 0.004 ms and thumbnail preference loading 0.0093 ms. The two steps explain very little of the difference. Initial layout alone took 9.36 ms, list creation and theming 18.11 ms, and ShowWindow 31.00 ms. These are total phase costs, not increases over 0.9. The measurements do not identify a single cause for the original difference.

0.10.1 creates controls at their final bounds and limits initial Windows theming to the controls that use it. Toolbar tooltips are initialized on first pointer use. An explicit folder skips the session-file lookup. All direct tests use explicit paths. A launch that restores tabs may behave differently.

## Thumbnail memory

**Ctrl+G** switches views. **Ctrl+wheel** scales the gallery between 55% and 180%. In **Settings → Thumbnails** you can enable small photos in Details, turn off video, PDF or folder previews individually, disable the Windows cache lookup or disable zoom and reset its value. Only small photos in Details start disabled.

Windows cache hits reuse existing thumbnails. On misses, Windows image codecs handle photos, and a short-lived copy of Veyndir handles a local video or the first page of a local PDF (up to 16 MiB). Each such decode has a five-second timeout. Video duration appears when available. Folder covers inspect at most 64 entries directly inside each visible folder on a fixed drive and try up to two photos. This can add disk reads even if folder totals are disabled. Reparse points and offline placeholders retain icons. The image decoder skips files over 64 MiB, 64 megapixels or 65,535 pixels per side.

| Stage | Private MiB | Working set MiB |
| --- | ---: | ---: |
| Default details | 3.57 | 22.58 |
| Gallery, first screen | 6.26 | 27.07 |
| After scrolling through 144 JPEGs | 15.41 | 36.23 |
| Back to details after 5.4 seconds | 6.16 | 25.62 |

The image cache is allocated on demand. Up to 144 scaled images at 168 × 118 pixels and four bytes per pixel need at most 10.89 MiB of cached pixels. Leaving the gallery frees those buffers. Codecs, image lists, in-flight work and allocator overhead affect total memory, so the process can stay above its initial size. The worker exits after four idle seconds.

[Three runs](gallery-0.10.1.csv) with 144 synthetic 960 × 640 JPEGs each. The [gallery script](../scripts/benchmark-gallery.ps1) switches views, scrolls in steps of nine files, measures at fixed intervals and verifies the active view. These samples are medians, not peak memory or image decode latency.

After returning to Details the three gallery runs ranged from 4.53 to 6.32 MiB. The median was 6.16 MiB, higher than the earlier 5.25 MiB on 0.10.0. These gallery tests were run at different times. This is separate from the paired startup test above.

**Earlier mixed media check (0.10.0).** One [interactive check](../scripts/test-thumbnails.ps1) used 12 synthetic JPEGs, a folder with two photos, a PDF and a three-second MP4. Private memory of the main process was 4.38 MiB with detail photos, 6.09 MiB in the gallery and 6.41 MiB at 140% zoom. The two successive decoder processes reached sampled private sizes of 15.50 and 50.05 MiB. Polling can miss higher peaks. These processes exit after decoding. Large videos and complex PDFs may use more.

The list control reported the view change in 13.0 ms and the new zoom spacing in 19.2 ms. A scroll request to item 15 returned in 0.8 ms. These are control responses from one run. Rendering continues asynchronously. In an earlier run some tiles still showed icons after 3.8 seconds. The screenshots allow 7.5 seconds for loading. Large uncached media folders can take longer. Zoom reuses existing pixels, so enlarged thumbnails may look soft.

To repeat, use a test folder with at least 15 entries, close other copies of the test executable and run `./scripts/test-thumbnails.ps1 -Exe $apps.Veyndir -Folder C:\Samples\Media -Output Trial`. The script temporarily changes two thumbnail preferences, restores them on exit and writes screenshots under `.build/Veyndir`. Review screenshots for private paths before sharing.

## Choosing by workflow

These are documented capabilities of the tested versions. Only the launch and memory numbers above come from this comparison test. Support for individual features depends on OS and configuration.

| App | Reasons to try it | Where to check the details |
| --- | --- | --- |
| Veyndir | Zoomable mixed-media tiles, cached folder sizes, quick path, temporary shelf, regex, color tags, duplicate finder, Space previews and optional Windows dialog helper | [0.10.1 guide](../docs/Handbuch.md) |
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

Use an interactive Windows desktop and PowerShell 7.3+. Get the Windows binaries from [Veyndir 0.10.1](https://github.com/kveikstudio/Veyndir/releases/tag/v0.10.1), [Veyndir 0.10.0](https://github.com/kveikstudio/Veyndir/releases/tag/v0.10.0), [Blood Explorer](https://github.com/DhruvProgrammer/blood-explorer/releases/tag/v0.2.0), [Opah](https://github.com/regueiroangel/opah/releases/tag/v0.1.1) and [VeinExplorer](https://github.com/davidsmorais/vein/releases/tag/0.4.1). Use the GUI executable for Opah. The Blood Explorer release tag is v0.2.0 although its EXE metadata reports 0.1.0.

Close other copies of the test apps first. Avoid opening windows or interacting with them during the test. The script closes its standalone test processes, forcibly if they do not exit, and closes only verified new Explorer windows. Temporary profiles remain in the directory printed at completion.

```powershell
$apps = @{
  Veyndir = 'C:\Apps\Veyndir\Veyndir.exe'
  Baseline = 'C:\Apps\Veyndir10\Veyndir.exe'
  BloodExplorer = 'C:\Apps\blood-explorer.exe'
  Opah = 'C:\Apps\opah\opah.exe'
  VeinExplorer = 'C:\Apps\VeinExplorer.exe'
}
./scripts/compare.ps1 @apps -Out comparison-0.10.1.csv
./scripts/compare.ps1 @apps -ShellOnly -Out shell-0.10.1.csv
./scripts/compare.ps1 @apps -PairOnly -Rounds 10 -Out pair-0.10.1.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 25 -Out rapid-0.10.1.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Out gallery-0.10.1.csv
```

Use a new PowerShell session for each invocation if modifying the embedded C# probe. No third-party executables are redistributed here.
