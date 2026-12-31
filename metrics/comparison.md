# Five Windows file managers compared

[Back to Veyndir](../README.md) · [Mixed runs](comparison-0.10.csv) · [Shared shell](shell-0.10.csv) · [Direct comparison](pair-0.10.csv) · [Thumbnails](#thumbnail-memory) · [Reproduce](#repeat-the-test)

## Responding window and memory

| App | Responding, 100 | Responding, 2,000 | Private MiB (100 / 2,000) | Working set MiB (100 / 2,000) |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.10.0** | 156.8 ms | 148.4 ms | 3.73 / 3.88 | 24.58 / 24.74 |
| Veyndir 0.9.0 | 128.0 ms | 168.7 ms | 3.76 / 3.90 | 24.57 / 24.74 |
| Blood Explorer v0.2.0 | 264.8 ms | 289.9 ms | 141.39 / 143.06 | 143.21 / 143.61 |
| Opah v0.1.1 | 275.9 ms | 287.1 ms | 133.41 / 140.88 | 94.73 / 95.51 |
| VeinExplorer 0.4.1 | 198.3 ms | 258.1 ms | 172.91 / 174.74 | 159.91 / 160.43 |
| Windows Explorer, new process | 552.9 ms | 677.3 ms | 180.95 / 183.09 | 257.99 / 259.52 |
| Windows Explorer, existing shell (memory delta) | 600.4 ms | 542.6 ms | +2.37 / +1.49 | +7.42 / +7.07 |

The first two columns after the app name are medians to a responding window in folders containing 100 and 2,000 files. Only the last row subtracts a memory baseline. Windows 11 build 26300, explorer.exe file version 10.0.26100.1421, Ryzen AI Max+ 395. Recorded 31 December 2026. Each series excludes one warm-up per folder. Decimal commas in the CSV files are quoted.

| App | Visible, 100 | Visible, 2,000 | Response range, 100 | Response range, 2,000 |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.10.0** | 116.2 ms | 94.1 ms | 125.4–190.7 ms | 135.0–189.8 ms |
| Veyndir 0.9.0 | 78.1 ms | 117.0 ms | 127.2–201.3 ms | 118.4–201.2 ms |
| Blood Explorer v0.2.0 | 212.0 ms | 228.1 ms | 235.4–2185.0 ms | 208.8–336.5 ms |
| Opah v0.1.1 | 212.2 ms | 210.4 ms | 258.4–293.8 ms | 248.1–408.0 ms |
| VeinExplorer 0.4.1 | 181.2 ms | 243.7 ms | 172.2–253.6 ms | 204.6–561.0 ms |
| Windows Explorer, new process | 545.6 ms | 534.1 ms | 536.2–651.5 ms | 534.8–845.6 ms |
| Windows Explorer, existing shell (memory delta) | 515.1 ms | 467.0 ms | 489.2–925.1 ms | 287.5–623.1 ms |

Five samples per cell after warm-up. Veyndir 0.10 used slightly less private memory than 0.9 in both folders. The median response was 28.8 ms slower with 100 entries and 20.3 ms faster with 2,000. Both builds answered sooner than the other applications at the median. The Windows shell delta is shown separately because the host process was already resident.

## Veyndir 0.9 and 0.10 head to head

Ten alternating warm launches per folder and executable, after one warm-up each. Medians average the two central samples.

| Files | Visible, 0.9 → 0.10 | Responding, 0.9 → 0.10 | Private MiB, 0.9 → 0.10 |
| ---: | ---: | ---: | ---: |
| 100 | 83.95 → 86.55 ms | 134.40 → 149.05 ms | 3.765 → 3.730 |
| 2,000 | 91.20 → 101.75 ms | 148.70 → 154.25 ms | 3.895 → 3.890 |

Private memory stayed within 0.04 MiB of 0.9. Median response was 14.65 ms slower with 100 files and 5.55 ms slower with 2,000. A [25-round startup test](rapid-0.10.csv) without the 1.2-second memory sampling delay also showed a slowdown. Median response went from 135.9 to 146.4 ms and from 136.3 to 150.3 ms respectively.

The release ZIP contains the measured executable from [Windows build 52963984040](https://github.com/kveikstudio/Veyndir/actions/runs/52963984040) and the updated guides, screenshots and measurements. EXE SHA-256 `cf3bb415e13dcd2270529d9606d8a0ea830d7a5a47f345bc9939ce17d0a0be3a`. The [0.9 baseline](https://github.com/kveikstudio/Veyndir/actions/runs/52953767869) comes from the previous release.

## Thumbnail memory

**Ctrl+G** switches views. **Ctrl+wheel** scales the gallery between 55% and 180%. In **Settings → Thumbnails** you can enable small photos in Details, turn off video, PDF or folder previews individually, disable the Windows cache lookup or disable zoom and reset its value. Only small photos in Details start disabled.

Windows cache hits reuse existing thumbnails. On misses, Windows image codecs handle photos, and a short-lived copy of Veyndir handles a local video or the first page of a local PDF (up to 16 MiB). Each such decode has a five-second timeout. Video duration appears when available. Folder covers inspect at most 64 entries directly inside each visible folder on a fixed drive and try up to two photos. This can add disk reads even if folder totals are disabled. Reparse points and offline placeholders retain icons. The image decoder skips files over 64 MiB, 64 megapixels or 65,535 pixels per side.

| Stage | Private MiB | Working set MiB |
| --- | ---: | ---: |
| Default details | 3.73 | 24.65 |
| Gallery, first screen | 6.38 | 29.09 |
| After scrolling through 144 JPEGs | 15.38 | 38.10 |
| Back to details after 5.4 seconds | 5.25 | 27.49 |

The image cache is allocated on demand. Up to 144 scaled images at 168 × 118 pixels and four bytes per pixel need at most 10.89 MiB of cached pixels. Leaving the gallery frees those buffers. Codecs, image lists, in-flight work and allocator overhead affect total memory, so the process can stay above its initial size. The worker exits after four idle seconds.

[Three runs](gallery-0.10.csv) with 144 synthetic 960 × 640 JPEGs each. The [gallery script](../scripts/benchmark-gallery.ps1) switches views, scrolls in steps of nine files, measures at fixed intervals and verifies the active view. These samples are medians, not peak memory or image decode latency.

**Mixed media check.** One [interactive check](../scripts/test-thumbnails.ps1) used 12 synthetic JPEGs, a folder with two photos, a PDF and a three-second MP4. Private memory of the main process was 4.38 MiB with detail photos, 6.09 MiB in the gallery and 6.41 MiB at 140% zoom. The two successive decoder processes reached sampled private sizes of 15.50 and 50.05 MiB. Polling can miss higher peaks. These processes exit after decoding. Large videos and complex PDFs may use more.

The list control reported the view change in 13.0 ms and the new zoom spacing in 19.2 ms. A scroll request to item 15 returned in 0.8 ms. These are control responses from one run. Rendering continues asynchronously. In an earlier run some tiles still showed icons after 3.8 seconds. The screenshots allow 7.5 seconds for loading. Large uncached media folders can take longer. Zoom reuses existing pixels, so enlarged thumbnails may look soft.

To repeat, use a test folder with at least 15 entries, close other copies of the test executable and run `./scripts/test-thumbnails.ps1 -Exe $apps.Veyndir -Folder C:\Samples\Media -Output Trial`. The script temporarily changes two thumbnail preferences, restores them on exit and writes screenshots under `.build/Veyndir`. Review screenshots for private paths before sharing.

## Choosing by workflow

These are documented capabilities of the tested versions. Only the launch and memory numbers above come from this comparison test. Support for individual features depends on OS and configuration.

| App | Reasons to try it | Where to check the details |
| --- | --- | --- |
| Veyndir | Zoomable mixed-media tiles, cached folder sizes, quick path, temporary shelf, regex, color tags, duplicate finder, Space previews and optional Windows dialog helper | [0.10.0 guide](../docs/Handbuch.md) |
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

Use an interactive Windows desktop and PowerShell 7.3+. Get the Windows binaries from [Veyndir 0.10](https://github.com/kveikstudio/Veyndir/releases/tag/v0.10.0), [Veyndir 0.9](https://github.com/kveikstudio/Veyndir/releases/tag/v0.9.0), [Blood Explorer](https://github.com/DhruvProgrammer/blood-explorer/releases/tag/v0.2.0), [Opah](https://github.com/regueiroangel/opah/releases/tag/v0.1.1) and [VeinExplorer](https://github.com/davidsmorais/vein/releases/tag/0.4.1). Use the GUI executable for Opah. The Blood Explorer release tag is v0.2.0 although its EXE metadata reports 0.1.0.

Close other copies of the test apps first. Avoid opening windows or interacting with them during the test. The script closes its standalone test processes, forcibly if they do not exit, and closes only verified new Explorer windows. Temporary profiles remain in the directory printed at completion.

```powershell
$apps = @{
  Veyndir = 'C:\Apps\Veyndir\Veyndir.exe'
  Baseline = 'C:\Apps\Veyndir09\Veyndir.exe'
  BloodExplorer = 'C:\Apps\blood-explorer.exe'
  Opah = 'C:\Apps\opah\opah.exe'
  VeinExplorer = 'C:\Apps\VeinExplorer.exe'
}
./scripts/compare.ps1 @apps -Out comparison-0.10.csv
./scripts/compare.ps1 @apps -ShellOnly -Out shell-0.10.csv
./scripts/compare.ps1 @apps -PairOnly -Rounds 10 -Out pair-0.10.csv
./scripts/compare.ps1 @apps -PairOnly -StartupOnly -Rounds 25 -Out rapid-0.10.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Out gallery-0.10.csv
```

Use a new PowerShell session for each invocation if modifying the embedded C# probe. No third-party executables are redistributed here.
