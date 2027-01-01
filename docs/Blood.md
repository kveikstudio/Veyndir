# Veyndir is written entirely in Blood

Version 0.21.0 builds a native Windows x64 file manager from Blood application sources alone. The tree contains **22,196 counted Blood lines, zero C lines and zero unresolved internal `lx_*` imports**. The previous release had 2,620 C lines and 395 distinct imports provided outside Blood.

## What 100% covers

All application logic and Windows adapters under [src](../src) are Blood, including the entry point, message loop, window procedures, COM callbacks, file operations and background workers. The old C translation unit and all its headers have been removed. The [storage probes](../tests/storage), [regex executable](../tests/regex) and [screenshot instrumentation](../tests/shots) also use Blood.

The percentage describes Veyndir source code. Windows still supplies Win32, COM, Shell, codecs and system libraries. The compiler supplies its runtime. The package includes the separately distributed bgrep tool for content search. Build, automation and measurement scripts use PowerShell and Windows command files, including .NET interop for UI automation.

## How the Windows interface works

- [Process state](../src/state.blood) lives in one address reservation. Blood commits the shared records and selected language storage at startup and commits the Quick Path inbox on demand. A private window class publishes the address for callbacks and workers. Its menu name holds four nonzero UTF-16 units. The class is never instantiated. The process owns the reservation until exit, including while decoder or search threads are returning.
- [Startup](../src/port_boot.blood) connects the controls. [Windows integration](../src/port_windows.blood) and [file operations](../src/port_undo.blood) supply their own callback and COM tables. The linker exports 66 registered callback names. [The build](../scripts/compile.ps1) checks each against the finished executable.
- The pinned compiler can omit functions referenced only through external services. [The roots generator](../scripts/roots.ps1) emits typed, unreachable references in Blood so the linker receives those definitions. [The locale generator](../scripts/locales.ps1) embeds UTF-8 messages with precomputed UTF-16 offsets. Both generated files are rebuilt from tracked sources.
- [Filtering](../src/view.blood) receives a stable query and regex handle per pass. [Sorting](../src/port_list.blood) passes the column and direction to the comparator through a synchronous context. Neither operation needs a shared-state lookup for every ordinary filename.
- This is x64-specific code. Explicit offsets and Win32 signatures need review when changing the target ABI. The previous C compile-time Windows SDK assertions are no longer available.

## Verify 0.21.0

Run these commands from a Windows checkout with the tools in the [build instructions](../README.md#build-from-source).

```powershell
./scripts/build.ps1 -CompileOnly
./scripts/check-blood-only.ps1 -RequirePure
./scripts/source-lines.ps1
./scripts/source-lines.ps1 -Revision b546e51
```

The independent link copies only Blood sources, Windows resources and the package manifest into a fresh directory. It rejects additional native source inputs. A successful link and the export-table check matter more than the source percentage alone.

Local verification included **142 VM tests, 57 regex cases, five session scenarios, six content checks, twelve window checks and the mixed-media gallery**. The isolated Windows probe exercised real file operations, byte-for-byte recovery from the Recycle Bin, Office and ZIP data, media decoding, folder sizes, duplicate detection and directory comparison. It supplied test replies for confirmations. Startup shortcuts were tested in a disposable directory. This run did not replace the live Win+E hook or test a Windows login.

[Performance comparison and raw data](../metrics/comparison.md) · [Test commands](#verification)

## Earlier migrations


## What moved in 0.20.0

Blood now controls startup, view refresh, the status line, folder selection, the sidebar and the onboarding flow. The [directory walker](../src/measure.blood) writes search hits into the worker's existing result vector. The [view code](../src/view_control.blood) totals selections without copying the selected names. The [archive bridge](../src/archive_bridge.blood) handles ZIP members shared by the archive browser and Office preview. The [gallery worker](../src/gallery_worker.blood) manages the lifetime of the thumbnail cache. Unicode regex classification, conflict and rename handling, undo history, the shelf and the second pane also moved further into Blood.

### C dependencies in 0.20.0

The production executable still links [native/native.c](https://github.com/kveikstudio/Veyndir/blob/v0.20.0/native/native.c). It owns shared mutable window state and buffers. The headers supply addresses of Win32 callbacks and COM vtables, check Windows SDK memory layouts, and bridge the remaining native operations. Some UI and file-operation logic remains, including parts of list paging, undo prompts and archive status messages. The current Blood implementation has no mutable globals. Removing this dependency requires passing state through the window, worker and callback lifetimes and replacing the remaining adapters.

In the 0.20.0 checkout, after preparing the compiler with `./scripts/build.ps1 -CompileOnly`, run [the link probe](../scripts/check-blood-only.ps1) with `./scripts/check-blood-only.ps1 -RequirePure`. It copies the sources to a fresh build directory, omits the native translation unit and asks the compiler to link the application. This diagnostic intentionally fails on 0.20.0. The linker reports missing application symbols including `lx_main_state`, `lx_ui_string` and `lx_paint_style` before reaching its diagnostic limit.

The source inventory counts distinct imported `lx_*` names after excluding exports provided by Blood itself. There were 446 in 0.19.0 and 395 in 0.20.0. Some are unused declarations or accessors to the same storage. Only a successful link without the native code would demonstrate its removal.

### Verification

The 0.20.0 Windows build passed 135 Blood tests, 57 regex cases, 21 storage and media groups, five session scenarios, six content checks, twelve window checks and the mixed thumbnail test. The tests include real file operations, Recycle Bin recovery, ZIP byte comparisons, Office documents, video playback, JPEG preview pixels and restoring a closed tab. Some confirmations use test responses. Keyboard and login fixtures do not replace a real system-wide hook or login test.


## What moved in 0.19.0

Blood calls Win32 directly and uses typed indirect calls for COM interfaces and optional Windows DLLs. The x64 build checks key structure sizes, field offsets and vtable slots against the Windows SDK. The file manager still runs as one native executable. Content search uses bgrep and some thumbnail codecs run in a short-lived second instance.

| Area | Blood entry points | C responsibilities that remain |
| --- | --- | --- |
| Desktop UI | [Startup](../src/startup.blood), [main window](../src/main_window.blood), [input](../src/events.blood), [onboarding](../src/welcome.blood), [drawing](../src/design_native.blood) | Shared handles, control state, resource and menu adapters |
| Browsing | [Tabs and paths](../src/tab_paths.blood), [row allocation](../src/rows.blood), [sort and selection](../src/list_ui.blood), [cells](../src/cell.blood), [Quick Path](../src/quick_native.blood), [Windows index](../src/folder_index.blood) | List state, status formatting, row buffers and callback entry points |
| File operations | [Shell](../src/shell_native.blood), [shelf](../src/panes_native.blood), [rename](../src/rename_native.blood), [archives](../src/archive_codec.blood), [undo](../src/undo_native.blood) | Undo records, callback tables, archive browser and password adapters |
| Preview | [Image decoding](../src/preview_native.blood), [Media Foundation](../src/video_native.blood), [PDF](../src/pdf.blood), [gallery](../src/gallery_ui.blood) | SDK constants and GUIDs, bitmap ownership, drawing and cache state |
| Windows integration | [Folder association](../src/folder_option.blood), [dialog button](../src/dialog_button.blood), [sidebar drops](../src/pin_drop.blood), [keyboard and login](../src/integration_native.blood) | COM vtables, Shell link creation, registration strings and callbacks |

The port keeps the selection and scroll anchor in the existing rows during the final sort. A second array of selected names would grow with the directory size. Optional codecs are resolved when the relevant feature is used.

### 0.19.0 verification

The Windows build passed 120 Blood checks and 57 native regex cases. The separate Windows storage run passed 21 groups including Recycle Bin recovery, ZIP extraction with byte checks, video seek and playback, folder cover pixels, tags and repeated worker cancellation. The interactive checks covered search, Office documents, navigation, sorting and mixed-media zoom. See the [performance report](../metrics/comparison.md) for measurements and raw data.

The standalone keyboard and login C programs use isolated fixtures. They supplement the Blood tests and do not install a system-wide hook or validate a real login. The storage harness simulates some confirmations while performing actual file operations.

## Intermediate build b62e567

The following local measurements compare two development commits before 0.19.0.

### Local comparison with 8b730c4

Each cell shows the previous build followed by the development build. Both ran on the same Windows host with alternating order. Medians exclude pass zero. The [21-round startup run](../metrics/blood-start.csv) measures time from process launch to the first visible window and the first reply to WM_NULL. The [five-round memory run](../metrics/blood-pair.csv) samples the main process after a further 1.2 seconds. It excludes on-demand helper processes.

| Files | Visible (ms) | Responsive (ms) | Private (MiB) | Working set (MiB) |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 50.1 → 47.8 | 78.5 → 73.3 | 3.56 → 3.58 | 22.60 → 22.70 |
| 2,000 | 52.3 → 48.0 | 80.5 → 76.7 | 3.72 → 3.70 | 22.76 → 22.82 |

Startup varied substantially. The shorter memory run had slower median starts for the development build at both sizes. These measurements do not establish a consistent speedup.

In the [five-round 20,000-file test](../metrics/blood-large.csv), time to the full list count increased from 133.35 to 147.63 ms. Private memory stayed at 5.641 MiB. The working set rose from 24.504 to 24.574 MiB. Filtering to 1,000 matches took 5.46 → 4.88 ms and clearing the filter took 9.01 → 7.82 ms. The unsigned executable grew from 798 to 873 KiB.

Reproduce with scripts/compare.ps1 using -PairOnly -StartupOnly -Rounds 21, then -PairOnly -Rounds 5. Run scripts/benchmark-large.ps1 with -Rounds 5. Supply -Baseline, -Veyndir and a unique -Out path for each run.

The tables below describe earlier releases. Their remaining work columns refer to the corresponding release.

## What moved in 0.18.0

| Area | Blood | Remaining native work |
| --- | --- | --- |
| [Message pump](../src/events.blood) | Win32 message retrieval and dispatch, shortcut routing, mouse navigation, wheel accumulation and tab commands | Control hit testing, focus, modal preview and Quick Path filters, window procedures |
| [Sidebar](../src/favorites.blood) | Drive enumeration, favorite profile reads, Unicode initialization, slot updates, duplicate and capacity checks | Known-folder identifiers, labels, list controls, profile writes and OLE drop target |
| [Office containers](../src/office_stream.blood) | ZIP traversal, byte budgets, member selection, short reads and [part order](../src/office.blood) | libarchive, buffer ownership and XmlLite |
| [Office output](../src/office_output.blood) | Text limits, row and cell assembly, shared strings, cached values, split formulas and UTF-16 boundaries | XML attributes, localized labels and display |
| [Modal windows](../src/dialogs.blood) | Shared dispatch for ten windows, keyboard actions, navigation and quit propagation | Window procedures, controls and drawing |
| [Transfer conflicts](../src/conflict.blood) | Source verification, sorting, target probes, collisions and alternate names | Dialog controls, shell transfers and string ownership |
| [File identity](../src/file_identity.blood) | Handle-based metadata checks, batch renaming, reversing moves and renames, empty-directory removal | Undo record ownership, shell fallback across volumes and Recycle Bin operations |

When multiple inputs have the same leaf name, their selection order breaks ties. The planner reserves all original names before proposing numbered alternatives. A batch rename or its inverse checks identity and changes the object through the same handle. An occupied destination cannot be replaced by this operation. Undoing folder creation only removes an empty, ordinary directory.

The Office reader accepts up to 4,096 ZIP headers and 128 numbered pages. It limits allocations for member data to 6 MiB per part and 16 MiB in total. These figures exclude XML parser memory and the text output buffers. Excel shared-string storage scales with the XML member size, up to 524,288 UTF-16 units and 16,384 offsets. Parsed part buffers are released before the next part is processed.

The Windows tests post F7, Space with and without the repeat bit, and both navigation mouse buttons to the application queue. The isolated storage test reloads Unicode favorites, checks a prohibited DTD, malformed XML, a large ZIP member and the output limit. The content test checks slide relationships and Excel shared strings, cached results and formulas split across XML nodes.

The storage test supplies conflict dialog choices and runs real copy and undo operations in a disposable directory. It also checks a replaced source, an occupied target, retrying an undo operation, a nonempty directory, and preserving the exit code across modal windows.

## What moved in 0.17.0

| Area | Blood | Remaining native work |
| --- | --- | --- |
| [Local files](../src/local_tree.blood) | Shared recursion for content search and duplicate discovery, depth and memory bounds | Search process, batch storage and progress signals |
| [Duplicates](../src/duplicates.blood) | File identity, streamed Windows hashing and byte confirmation | Windows cryptography provider, memory comparison and result display |
| [Folder comparison](../src/compare.blood) | Directory enumeration on each side, cancellation and memory budget | Native storage and control updates |
| [Archives](../src/archive_stream.blood) | ZIP tree traversal, collision retries, stream validation, timestamps and incomplete output cleanup | libarchive and Windows file operations |
| [Text preview](../src/preview_read.blood) | Bounded reads, binary detection, encoding and truncation | Windows text conversion and display |
| [Video](../src/video.blood) and [images](../src/raster.blood) | Playback loop, frame pacing, seek and replay, scale and orientation plans | Media Foundation, WIC, synchronization and pixel buffers |

Run `./scripts/test-storage.cmd` to exercise local file operations and preview boundaries. For playback coverage, pass a short local MP4, for example `./scripts/test-storage.cmd video C:\Samples\sample.mp4`. The release check used a three-second clip.

## What moved in 0.16.0

| Area | Blood | Remaining native work |
| --- | --- | --- |
| [Directory enumeration](../src/directory.blood) | Win32 search handles, UTF-16 names, sizes and attributes | SDK layout checks and provider-specific cloud calls |
| [Main list](../src/listing.blood) and [right pane](../src/panes.blood) | Opening folders, page budget, filtering, right-pane cancellation and watch setup | Allocate rows, schedule threads and publish snapshots to controls |
| [Size and search workers](../src/measure.blood) | On-disk-only traversal, totals and name, extension, size and regex filter dispatch | Job queue, cancellation signal and result storage |
| [Quick Path](../src/quick_view.blood) | History, list updates, keyboard navigation, [directory scans and previews](../src/quick_tree.blood) | Index provider, sorting callback, synchronization and drawing |
| [Gallery](../src/gallery_jobs.blood) | Off-screen eviction, decoder selection, folder photo discovery and limits | Native image codecs, pixel buffers and worker wakeups |
| [Shelf](../src/shelf.blood) | Deduplication, path relationships, capacity growth and completion mask | Persistent window storage, identity stamps, prompts and Shell operations |

The [shared directory code](../src/directory.blood) uses one Windows find record per active level. The size worker reuses the job's path and no longer allocates a separate heap cursor for every folder. It retains the depth limit of 160 and the on-disk-only flag. Hidden files count toward folder totals even when filtered out of search results.

## What moved in 0.15.0

| Area | Blood | Remaining native work |
| --- | --- | --- |
| [Paths](../src/paths.blood) | UTF-16 joins, relative addresses, environment expansion, parent navigation and normalization | Supply the selected row, initial location and Windows controls |
| [File operations](../src/file_state.blood) | Create folders with collision retries and [rename files](../src/rename.blood) through Win32 | Localize names and attach undo records |
| [Commands](../src/commands.blood) | Route actions, including search restrictions, multi-selection and gallery switching | Invoke controls, dialogs and Shell actions |
| [Selection](../src/selection.blood) | Read dropped files, choose copy or move, format clipboard paths, dispatch pane transfers and recycling | Own batch memory, handle shell conflicts and record actual destinations |
| [Sessions](../src/session.blood) | Read, validate, write, close and replace session files through Win32 | Locate the opt-in file, detect explicit launches and open the stream |

Blood now calls Windows DLLs directly using the symbols listed in [package.blood](../package.blood). File selections use per-command storage. Session paths are read into the tab buffers, and existing session files retain the same binary format.

## What moved in 0.14.0

| Area | Blood | Remaining native work |
| --- | --- | --- |
| [Office](../src/office.blood) | Member allowlist, sheet and slide order, text and cell state, shared string lookup, boolean and formula routing | XmlLite with DTDs prohibited, bounded buffers, ZIP reads and passive legacy metadata |
| [Content search](../src/grep.blood) | Walk limits, batch planning, Windows argument escaping and result parsing | File enumeration, child process, pipes, encoding conversion and display |
| [Quick Path](../src/quick_tree.blood) | Order of immediate sources, recursive traversal, cancellation points and offline directory exclusions | Windows index, directory handles, synchronization and controls |
| [Archives](../src/archive_stream.blood) | Read and write traversal, per-entry decisions, name retries, byte and entry budgets | Windows file handles, codec streams, prompts and cleanup |
| [Folder sizes](../src/size_queue.blood) | Visible-first scheduling, scan cursor, failed submissions and invalidation | Windows notifications, worker threads and metadata |
| [Folder covers](../src/cover.blood) | Frame geometry, centered crops and pixel composition | Directory enumeration, codecs and bitmap lifetime |

The directory walkers use a fixed cursor per active level. The Windows build checks each native cursor size against the corresponding stack storage. The Quick Path scan and content search start on demand. Search and ZIP work remain bounded. The content-search executable ships in `tools` and starts only on request.

The native code still includes application logic alongside Windows adapters. The largest areas by source lines are file operations (3,942), media and preview (2,519), the main window and session bridge (1,951), controls (1,579), search (891) and Windows integration (804). These are file group totals, not a count of code that must remain in C.

## What moved in 0.13.0

| Area | Blood | Remaining native work |
| --- | --- | --- |
| [Space usage](../src/usage.blood) | Rank the ten largest entries, count partial results, preserve selection, form the remainder and split the treemap | Read row metadata, draw labels and handle the window |
| [Favorites](../src/favorites.blood) | Plan Ctrl+D and multi-folder drops against the same snapshot, detect duplicates, reuse gaps and report partial writes | Shell drop data, folder checks, Windows comparisons and INI access |
| [Listing](../src/listing.blood) | Page boundaries, hidden files, cloud traversal and folder-size eligibility | Find handles, high-resolution timer, Cloud Files API and row allocation |
| [File views](../src/view.blood) | Filter precedence, building the visible row index, detecting sorted input, selection totals, status and size formatting | Windows text comparisons, sorting primitive, list control and localization |
| [Icons](../src/icons.blood) and [gallery](../src/gallery_view.blood) | Rasterize generic icons into Windows pixel memory, clamp zoom and calculate DPI-aware tile spacing | GDI bitmap lifetime, drawing and scroll position |
| [Preview](../src/preview.blood) | Format routing, text encoding detection, in-place CRLF expansion and keyboard navigation | Read files, convert character sets, decode media and display controls |

The treemap borrows the same eleven boxes as before. The listing writes row handles into the existing view array. Preview text already using CRLF keeps its original buffer. LF-only text grows to the exact normalized length. None of these changes adds a background service.

An isolated native check filled ten favorite slots, removed one by case-insensitive name, reused the gap and verified duplicates and overflow. It also checked the byte total, aggregate, preserved selection and full tile coverage on a synthetic 13-entry chart. The interactive test opens the actual chart and follows the selected file into its text preview.

## What moved in 0.12.0

| Area | Blood | Remaining native work |
| --- | --- | --- |
| [Session](../src/session.blood) | Decode and validate records, select up to 32 tabs around the active one, save paths and gallery flags | Windows path checks, file handles and atomic replacement |
| [File actions](../src/file_state.blood) | Retry name collisions when creating a folder and apply the [batch filename rules](../src/rename.blood) to F2 | Localized names, filesystem operations, refresh and prompts |
| [Color tags](../src/file_state.blood) | Check folder identity, record boundaries, colors and entry limits in place | Registry access, name lookup and rendering |
| [Dual pane](../src/panes.blood) | Route shortcuts by focus and suppress repeated transfers | Read keyboard state, focus controls and execute commands |

Session restore reads UTF-16 directly into each tab. This removes a temporary 64 KiB path buffer when restoring saved tabs. The direct startup benchmark opens explicit folders and bypasses this code. It therefore cannot measure the reduction in transient memory during restore.

An isolated Windows build redirected the session file to a temporary directory. Sessions with 3 and 32 tabs round-tripped byte for byte. Truncated data and a 33-tab header opened one default tab. An explicit path left the saved file untouched.

## What moved in 0.11.0

| Area | Blood | Remaining native work |
| --- | --- | --- |
| [Batch rename](../src/rename.blood) | Filename validity, search and replacement, numbered tokens, UTF-16 limits | Dialog, Windows comparisons, file moves |
| [Compare folders](../src/compare.blood) | Recursive walk, merging sorted names, classifying differences and enforcing limits | Enumeration, sorting, cancellation and reporting |
| [Folder sizes](../src/sizecache.blood) | Cache slots, eviction, expiry, refresh timing and worker budget | Notifications, actual cache storage, threads and scheduling visible entries |
| [Duplicates](../src/duplicates.blood) | Group by size and digest, exclude hard links, require byte confirmation | File handles, Windows hashing, byte reads, sorting and results |
| [Quick path](../src/quick.blood) and [filters](../src/filter.blood) | Abbreviations, scoring, query operators, navigation and result budgets | Windows index, traversal, Unicode comparison and rendering |
| [Conflict planning](../src/conflict.blood) | Group targets, reserve names, resolve skip and cancellation rules | Filesystem queries and prompts |
| [Undo](../src/undo.blood) | Bounded history, file identity and change checks, partial results and retry decisions | Windows shell operations and Recycle Bin |
| [Shelf](../src/shelf.blood) | Selection, transfer checks, partial success and keeping unresolved entries | Native paths, menu and file operations |
| [Regular expressions](../src/regex.blood) | Parser, compiler and bounded Thompson matcher | Allocation and Unicode character services |
| [Archives](../src/archive.blood) | Type detection, path validation, normalization, subtree selection and browser paths | Archive codecs, extraction, passwords and windows |
| [Thumbnails](../src/gallery.blood) | Format choice, cache admission, recency and pending queue | Image buffers, synchronization, visible rectangles, Windows cache and decoders |
| [Commands](../src/commands.blood) | Key combinations, modifier precedence, toolbar mapping and search restrictions | Events, focus, selection, individual window shortcuts and command execution |
| [Layout and themes](../src/layout.blood) | Frame geometry, scaling and palette calculations | Controls, drawing, settings and Windows theme APIs |

## Source size

| Release | Blood lines | C lines including headers | Blood share |
| --- | ---: | ---: | ---: |
| 0.10.1 | 233 | 12,663 | 1.8% |
| 0.11.0 | 1,789 | 12,071 | 12.9% |
| 0.12.0 | 1,888 | 12,039 | 13.6% |
| 0.13.0 | 2,336 | 11,876 | 16.4% |
| 0.14.0 | 2,818 | 11,686 | 19.4% |
| 0.15.0 | 3,148 | 11,449 | 21.6% |
| 0.16.0 | 3,547 | 11,167 | 24.1% |
| 0.17.0 | 4,030 | 10,805 | 27.2% |
| 0.18.0 | 4,605 | 10,556 | 30.4% |
| 8b730c4 | 5,809 | 10,066 | 36.6% |
| b62e567 | 12,180 | 6,122 | 66.6% |
| 0.19.0 (original count) | 16,337 | 3,746 | 81.3% |
| 0.19.0 (recount) | 16,713 | 3,746 | 81.7% |
| 0.20.0 | 18,503 | 2,620 | 87.6% |
| 0.21.0 | 22,196 | 0 | 100% |

Run [`./scripts/source-lines.ps1`](../scripts/source-lines.ps1) in a Git checkout to repeat the count.

Until 0.19.0 the script stopped counting at the first test in each file. This missed production functions that followed tests in six modules. The updated script skips individual tests. To reproduce the corrected baseline, run `./scripts/source-lines.ps1 -Revision f58d63d`. Earlier rows retain their historical counts.

These are physical lines with code under `src` and `native`. The count excludes blank lines, comments, generated files, `shots.h`, separate test files and Blood test blocks. It includes declarations, braces, C preprocessor directives and native adapters. Formatting and adapter code affect the totals. Line counts cannot measure execution time or the proportion of features implemented in each language.

## Verification

Run `./scripts/build.ps1 -CompileOnly` on a configured Windows build host. It checks locale keys, compiles the program, runs the Blood VM tests, checks keyboard and login rules, and builds a native regex test program against the same Blood source. The build does not depend on the local differential test fixtures used during development.

For a separate interactive check, use PowerShell 7.3 or later and run `./scripts/test-ports.ps1 -Exe ./Veyndir.exe`. The script starts a test window, checks file and folder filters, exercises Quick Path, adds a selection to the shelf twice, verifies deduplication, cancels a rename preview, checks numeric ordering and creates two folders with colliding default names. It uses synthetic files. Close other test windows before benchmarking.

With an extracted release, run `./scripts/test-content.ps1 -Exe <path-to-Veyndir.exe>` in a fresh PowerShell process. It opens synthetic Word, PowerPoint and Excel files, checks a formula and a shared string, searches nested files with a quoted literal and trailing backslash, verifies the size filter after adding and removing a nested file, and checks that Quick Path ignores a matching filename. After the normal build, run `./scripts/test-storage.cmd` to test the favorites and treemap adapters in an isolated executable. It also checks ZIP creation, browsing, selective extraction and byte equality of a file under a Japanese folder name. The script creates its own directory under `.build` and leaves the fixtures there for inspection.

The storage probe exercises renaming, pane copies, moves, cancellation, recycling and recovery on disposable files. It supplies confirmation replies in the test build and uses a private HDROP block to avoid replacing the user's clipboard. The address tests exercise quotes, environment variables, relative paths and parent navigation.

To include a local video fixture, run `./scripts/test-storage.cmd video C:\Samples\sample.mp4`. This also checks a real shortcut in the test directory, translated file-picker prompts, the keyboard repeat and release paths, worker lifetimes and gallery pixels.

Run `./scripts/test-storage.cmd session` to build an isolated window with its own session location. This checks 3 and 32 tabs, a truncated record, an excessive count, and an explicit destination. Valid sessions must retain their active tab and file hash.

Development checks also compared 57,600 rename cases, 12,000 Quick Path cases, 4,050 layouts and 20,485 palettes with the previous C implementation. The regex comparison checked acceptance of 20,000 patterns and 58,056 match results. Isolated native tests exercised file conflicts, copy and move guards, Recycle Bin recovery, duplicate confirmation and a ZIP round trip. Some interactive prompts were simulated in the isolated tests.

See [timings, memory and reproduction commands](../metrics/comparison.md) for experiments using the release binaries.
