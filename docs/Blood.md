# Which parts of Veyndir use Blood?

Veyndir ships as a native Windows x64 executable. Blood owns application rules and algorithms. C connects them to Windows and still implements substantial parts of the interface and file operations. A module can call between the two languages without launching a helper or copying a complete list of filenames.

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

These are physical lines with code under `src` and `native`. The count excludes blank lines, comments, generated files, `shots.h`, separate test files and trailing Blood test blocks. It includes declarations, braces, C preprocessor directives and native adapters. Formatting and adapter code affect the totals. Line counts cannot measure execution time or the proportion of features implemented in each language.

## Verification

Run `./scripts/build.ps1 -CompileOnly` on a configured Windows build host. It checks locale keys, compiles the program, runs the Blood VM tests, tests shortcut and login behavior, and builds a native regex test program against the same Blood source. The build does not depend on the local differential test fixtures used during development.

For a separate interactive check, use PowerShell 7.3 or later and run `./scripts/test-ports.ps1 -Exe ./Veyndir.exe`. The script starts a test window, checks file and folder filters, exercises Quick Path, adds a selection to the shelf twice, verifies deduplication, cancels a rename preview, checks numeric ordering and creates two folders with colliding default names. It uses synthetic files. Close other test windows before benchmarking.

Development checks also compared 57,600 rename cases, 12,000 Quick Path cases, 4,050 layouts and 20,485 palettes with the previous C implementation. The regex comparison checked acceptance of 20,000 patterns and 58,056 match results. Isolated native tests exercised file conflicts, copy and move guards, Recycle Bin recovery, duplicate confirmation and a ZIP round trip. Some interactive prompts were simulated in the isolated tests.

See [timings, memory and reproduction commands](../metrics/comparison.md) for experiments using the release binaries.
