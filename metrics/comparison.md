# Five Windows file managers compared

[Back to Veyndir](../README.md) · [Mixed runs](comparison-0.9.csv) · [Shared shell](shell-0.9.csv) · [Direct comparison](pair-0.9.csv) · [Thumbnails](#thumbnail-memory) · [Reproduce](#repeat-the-test)

## Responding window and memory

| App | Responding, 100 | Responding, 2,000 | Private MiB (100 / 2,000) | Working set MiB (100 / 2,000) |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.9.0** | 94.4 ms | 264.4 ms | 3.57 / 3.73 | 22.56 / 22.74 |
| Veyndir 0.8.0 | 106.6 ms | 131.2 ms | 5.24 / 5.39 | 24.43 / 24.57 |
| Blood Explorer v0.2.0 | 262.6 ms | 244.9 ms | 142.36 / 143.14 | 143.29 / 143.53 |
| Opah v0.1.1 | 229.4 ms | 353.8 ms | 134.00 / 141.12 | 92.65 / 93.24 |
| VeinExplorer 0.4.1 | 222.9 ms | 174.6 ms | 173.21 / 174.21 | 160.13 / 160.68 |
| Windows Explorer, new process | 592.0 ms | 652.8 ms | 181.48 / 180.85 | 262.62 / 261.20 |
| Windows Explorer, existing shell (memory delta) | 387.1 ms | 414.0 ms | +1.52 / +1.77 | +2.12 / +3.66 |

The first two columns after the app name are medians to a responding window in folders containing 100 and 2,000 files. Only the last row subtracts a memory baseline. Windows 11 build 26300, explorer.exe file version 10.0.26100.1421, Ryzen AI Max+ 395. Recorded 31 December 2026. Each series excludes one warm-up per folder. Decimal commas in the CSV files are quoted.

**Mixed run, five samples per cell.** Veyndir 0.9 had the lowest median response time with 100 files. At 2,000 files 0.8, VeinExplorer and Blood Explorer responded sooner. The fastest standalone non-Veyndir app was VeinExplorer in both folders. Opah used the smallest working set of the three other Blood apps. An extra window in the existing Windows shell added less private memory than launching a separate process.

| App | Visible, 100 | Visible, 2,000 | Response range, 100 | Response range, 2,000 |
| --- | ---: | ---: | ---: | ---: |
| **Veyndir 0.9.0** | 64.4 ms | 160.4 ms | 72.0–224.2 ms | 88.0–407.4 ms |
| Veyndir 0.8.0 | 83.8 ms | 95.3 ms | 95.0–198.8 ms | 112.9–765.5 ms |
| Blood Explorer v0.2.0 | 207.0 ms | 193.8 ms | 200.6–339.5 ms | 155.5–325.6 ms |
| Opah v0.1.1 | 176.5 ms | 246.0 ms | 190.2–1034.4 ms | 189.1–905.1 ms |
| VeinExplorer 0.4.1 | 210.7 ms | 163.3 ms | 153.2–463.1 ms | 154.5–512.7 ms |
| Windows Explorer, new process | 591.7 ms | 652.7 ms | 530.2–965.3 ms | 415.6–964.8 ms |
| Windows Explorer, existing shell (memory delta) | 328.3 ms | 350.0 ms | 378.4–868.0 ms | 383.3–526.5 ms |

## Veyndir 0.8 and 0.9 head to head

To follow up on the variation in the mixed run, the same two GitHub-built executables were run side by side in a **separate alternating series of ten measured rounds** per folder. Launch order switches on each pass. The median for an even sample averages the two central observations. These timings do not replace the mixed run above.

| Version | Files | Visible | Responding | Private MiB | Working set MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0.8.0 | 100 | 113.05 ms | 145.10 ms | 5.245 | 24.410 |
| 0.9.0 | 100 | 84.20 ms | 154.85 ms | 3.570 | 22.570 |
| 0.8.0 | 2,000 | 136.40 ms | 181.65 ms | 5.415 | 24.585 |
| 0.9.0 | 2,000 | 83.55 ms | 122.30 ms | 3.715 | 22.720 |

Private memory fell by 32% and 31% respectively. The 0.9 window appeared earlier in both direct tests. Its first response was 9.75 ms later in the smaller folder and 59.35 ms earlier in the larger one. Both timing differences changed direction between the mixed run and the direct run. Process memory was more consistent. Version 0.9 draws two lightweight generic icons locally instead of querying the shell for them during startup. The 0.9 executable grew from 616 KiB to 703.5 KiB.

The tested 0.9 executable has SHA-256 `88f8d2dce8ee2bbe21c48da6b92e4129977cb624c036305585d962c2124c2650`. The release ZIP includes the measured binary from the workflow below and the updated guides and results. Its ZIP checksum covers the entire package.

[0.9 Windows build](https://github.com/kveikstudio/Veyndir/actions/runs/52953767869) · [0.8 Windows build](https://github.com/kveikstudio/Veyndir/actions/runs/52950909522) · [Earlier 0.8 comparison](https://github.com/kveikstudio/Veyndir/blob/f9c1ec1/metrics/comparison.md)

## Thumbnail memory

**Ctrl+G** switches between details and the gallery. Space opens a larger preview. The gallery loads image thumbnails for visible tiles in the background. Windows codecs determine support for PNG, JPEG, BMP, GIF, TIFF, WebP, HEIC, AVIF and ICO. The gallery skips placeholders, reparse points, images over 64 MiB or 64 megapixels, and dimensions over 65,535 pixels. The detail view uses generic file and folder icons. PDF and video previews are available via Space.

| Stage | Private MiB | Working set MiB |
| --- | ---: | ---: |
| Details before entering gallery | 3.62 | 22.63 |
| Gallery, first screen | 7.27 | 25.59 |
| After scrolling through 144 JPEGs | 16.35 | 34.61 |
| Back to details after 5.4 seconds | 5.48 | 24.16 |

The image cache is allocated on demand. Up to 144 scaled images at 168 × 118 pixels and four bytes per pixel need at most 10.89 MiB of cached pixels. Leaving the gallery frees those buffers. Codecs, image lists, in-flight work and allocator overhead affect total memory, so the process can stay above its initial size. The worker exits after four idle seconds.

[Three runs](gallery-0.9.csv) with 144 synthetic 960 × 640 JPEGs each. The [gallery script](../scripts/benchmark-gallery.ps1) switches views, scrolls in steps of nine files, measures at fixed intervals and verifies the active view. These samples are medians, not peak memory or image decode latency.

## Choosing by workflow

These are documented capabilities of the tested versions. Only the launch and memory numbers above come from this comparison test. Support for individual features depends on OS and configuration.

| App | Reasons to try it | Where to check the details |
| --- | --- | --- |
| Veyndir | Cached folder sizes, quick path, temporary shelf, regex, color tags, duplicate finder, Space previews and optional Windows dialog helper | [0.9.0 guide](../docs/Handbuch.md) |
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

Use an interactive Windows desktop and PowerShell 7.3+. Get the Windows binaries from [Veyndir 0.9](https://github.com/kveikstudio/Veyndir/releases/tag/v0.9.0), [Veyndir 0.8](https://github.com/kveikstudio/Veyndir/releases/tag/v0.8.0), [Blood Explorer](https://github.com/DhruvProgrammer/blood-explorer/releases/tag/v0.2.0), [Opah](https://github.com/regueiroangel/opah/releases/tag/v0.1.1) and [VeinExplorer](https://github.com/davidsmorais/vein/releases/tag/0.4.1). Use the GUI executable for Opah. The Blood Explorer release tag is v0.2.0 although its EXE metadata reports 0.1.0.

Close other copies of the test apps first. Avoid opening windows or interacting with them during the test. The script closes its standalone test processes, forcibly if they do not exit, and closes only verified new Explorer windows. Temporary profiles remain in the directory printed at completion.

```powershell
$apps = @{
  Veyndir = 'C:\Apps\Veyndir\Veyndir.exe'
  Baseline = 'C:\Apps\Veyndir08\Veyndir.exe'
  BloodExplorer = 'C:\Apps\blood-explorer.exe'
  Opah = 'C:\Apps\opah\opah.exe'
  VeinExplorer = 'C:\Apps\VeinExplorer.exe'
}
./scripts/compare.ps1 @apps -Out comparison-0.9.csv
./scripts/compare.ps1 @apps -ShellOnly -Out shell-0.9.csv
./scripts/compare.ps1 @apps -PairOnly -Rounds 10 -Out pair-0.9.csv
./scripts/benchmark-gallery.ps1 -Veyndir $apps.Veyndir -Out gallery-0.9.csv
```

Use a new PowerShell session for each invocation if modifying the embedded C# probe. No third-party executables are redistributed here.
