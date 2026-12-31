# Measurement notes

[Current 0.9 comparison with 0.8, Windows and other Blood file managers](comparison.md) · [Thumbnail measurements](comparison.md#thumbnail-memory)

## Historical 0.8 probes

Use PowerShell 7.3 or later on an interactive Windows desktop. Build first with `./scripts/build.ps1 -CompileOnly`. Keep other activity low and leave the test windows alone.

- `./scripts/benchmark.ps1 -Rounds 5 -Out runs.csv` creates two temporary flat directories. It starts a fresh process for each run, suppresses the first-run tour, times a visible top-level window and the first WM_NULL response, samples memory 1.2 seconds later, and closes that process. The probe polls roughly every 3 ms. Response time excludes waiting for all background tasks. Private bytes measure committed private memory. Working set includes shared resident pages. The checked-in CSV uses decimal commas inside quoted fields.
- `./scripts/scan.ps1` builds an instrumented variant in `.build/probe`, then creates 20 top-level folders, 25 subfolders each, 40 files of 64 bytes each. It alternates disabled and enabled pairs across eight fresh processes. Output is `.build/probe/scan.csv`. Allow a few minutes. The test removes the generated fixture.

## Folder scan

The scan baseline used the multilingual development build before the new theme and tour. It measures the entire process, including startup. Phase 0 samples when the 20 rows have loaded and all scheduled sizes have returned. Phases 1 and 2 follow at about 5.6 and 7.6 seconds. Peaks are maxima sampled by the UI loop and can miss brief spikes. CPU time is cumulative kernel plus user time. The enabled runs all returned 1,280,000 logical bytes.

| Median across four runs per setting | Off | On |
| --- | ---: | ---: |
| Initial completion | 139.5 ms | 213 ms |
| Process CPU through completion | 109 ms | 156 ms |
| Sampled peak private through completion | 4.64 MiB | 5.18 MiB |
| Private at phase 2 | 5.41 MiB | 5.44 MiB |

The fixture is small enough to benefit from the filesystem cache. CPU and elapsed times vary between runs. This test does not measure uncached physical disk reads, network shares or cloud hydration.
