<p align="center"><img src="docs/Veyndir.png" width="104" alt="Veyndir folder icon"></p>

# Veyndir

A small, keyboard-friendly Windows 11 x64 file manager by Kveik Studio. Jump straight to a folder, see where the space went and gather files from several tabs before deciding where to put them.

[Download the unsigned ZIP](https://github.com/kveikstudio/Veyndir/releases/latest) · [Deutsches Handbuch](docs/Handbuch.md) · [Builds](https://github.com/kveikstudio/Veyndir/actions/workflows/windows.yml) · [Report a bug](https://github.com/kveikstudio/Veyndir/issues)

## Veyndir vs. Windows File Explorer

How quickly does a folder open, and how much CPU time and RAM does it take? These are medians from **five warm opens** per case on one Windows 11 PC. The order rotated between rounds.

| Files | App | Visible (ms) | Responsive (ms) | CPU time (ms) | Private RAM (MiB) | Working set (MiB) |
| ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 100 | **Veyndir 0.21.0** | 43.0 | 76.4 | 140.6 | 3.59 | 22.89 |
| 100 | Explorer, new process | 804.5 | 890.9 | 2015.6 | 172.30 | 252.36 |
| 100 | Explorer, existing shell (change) | 356.7 | 440.2 | 1187.5 | 2.23 | 5.01 |
| 2,000 | **Veyndir 0.21.0** | 40.5 | 69.5 | 125.0 | 3.71 | 23.04 |
| 2,000 | Explorer, new process | 716.9 | 717.0 | 2140.6 | 172.67 | 252.61 |
| 2,000 | Explorer, existing shell (change) | 351.8 | 446.2 | 1171.9 | 2.59 | 5.85 |

**Speed** measures time from requesting the folder until the window appears and answers a message. The list can still be filling in. **CPU time** adds up work across threads through 1.2 seconds after that response. It can exceed elapsed time. Both **RAM** columns are sampled then and overlap.

For an existing shell, CPU and RAM show the change in the running Explorer process, including any concurrent shell activity. A new process shows its total usage. Only the window owner is measured. Results vary with hardware, caches and background load.

[Raw data](metrics/explorer-0.21.csv) · [How to reproduce](metrics/comparison.md#direct-windows-explorer-test) · [Five file managers compared](metrics/comparison.md) · [20,000 files](metrics/comparison.md#large-folder-and-regex-filtering)

![Midnight theme with violet accents, color tags and folder sizes](docs/screenshots/Midnight.png)

## First launch

1. Download the Windows x64 ZIP and matching `.sha256` file from the same release. The app is **unsigned**. Windows may show an unknown-publisher warning. Check the source and verify the checksum before running it. A matching checksum checks file integrity only.
2. Extract the entire ZIP into a stable, user-writable folder. Keep `tools` next to `Veyndir.exe` for text search. Run the EXE as a normal user.
3. Try the three-step tour. Type a few letters, press Enter, then try **Ctrl+Space** on the sample file. Pick an appearance and finish, or skip the tour. Reopen it from **… → Getting started**.

```powershell
Get-FileHash .\Veyndir-0.21.0-windows-x64-unsigned.zip -Algorithm SHA256
Get-Content .\Veyndir-0.21.0-windows-x64-unsigned.zip.sha256
```

| Find a folder | Try the shelf | Choose a theme |
| --- | --- | --- |
| ![Folder picker](docs/screenshots/Tour.png) | ![Practice shelf](docs/screenshots/Shelf.png) | ![Appearance and optional Win+E](docs/screenshots/Theme.png) |

**… → Settings** offers Windows, Light, Dark, Paper, Midnight and Pure black appearance. Choose an accent preset, the Windows accent or a custom color. The Windows setting follows the app color preference. System dialogs, shell menus and some native controls use Windows colors. Media previews have a dark background.

Language follows Windows automatically, with English as fallback. Choose **Deutsch, English, Español, Français, Italiano, Português (Brasil), 简体中文 or 日本語** in Settings → Language and reopen the app. Existing windows and the tray helper keep their current language until restarted.

## What you can do

| Task | Shortcut or action | Behavior and limits |
| --- | --- | --- |
| Jump to folders | Ctrl+P, arrows, Enter | Folders only. Searches recent and pinned paths, the Windows index and local drives. Ctrl+Enter opens a new tab. Results depend on access and indexing. |
| Use tabs | Ctrl+T / W / Shift+T | New, close or reopen. Optional session restore saves up to 32 tabs. |
| Navigate | Ctrl+L, Alt+← / → / ↑ | Edit path, back, forward or up. Drag folders to the sidebar or use Ctrl+D to pin up to ten. |
| Find files | Ctrl+F, Ctrl+Shift+F | Filter here or search below. Try `ext:pdf`, `:folders`, `:files`, `>100MB`. Recursive search returns up to 4,096 matches. Ctrl+H toggles hidden entries. |
| Match a pattern | Ctrl+F, then `re:^IMG_\d{4}\.jpg$` | Case-insensitive file and folder name matching, also in deep search. Supports groups, alternatives, classes and bounded repeats. No backreferences or lookaround. |
| Color tags | Right-click → Color tags | Seven colors. Filter the current folder with `tag:*` or `tag:red`. Tags stay at the original path when files move or are renamed. |
| Find duplicates | … → Find duplicates | Local drives. Size grouping, streamed SHA-256 and a final byte comparison. Read-only, cancelable. Double-click to reveal a match. |
| Find text | Ctrl+Alt+F | Local literal search via bgrep on demand. Up to 64 MiB per file, 100 matches per file and 500 total. |
| See storage | F7, F5 | Logical sizes on local fixed drives. **≈** previous value while refreshing, **…** pending, **≥** partial, **—** unavailable. F5 rescans. |
| Browse media | Ctrl+G, Space, arrows | Gallery, images, text, PDF, Office excerpts, muted video and archives. Support depends on Windows codecs. Online-only previews are skipped. |
| Collect files | Ctrl+Space, Ctrl+Shift+Space | Add references from different locations. Open the shelf at the destination and copy or move the batch. Clearing it leaves originals alone. Closing the window clears the shelf. |
| Work side by side | F9, Ctrl+← / → | Open a second pane and copy across. |
| Compare folders | F8 | Compares paths, types, sizes and timestamps. Equal metadata does not prove equal contents. |
| Rename | F2 / Ctrl+F2 | Single or batch with preview. Try `{name}-{n:03}`. |
| Archives | Double-click ZIP, RAR, 7z or TAR | Browse or extract all or selected entries, including compressed TAR where supported. Create ZIP. Password prompt for encrypted ZIP. Encrypted 7z and RAR require the separately installed 7-Zip File Manager. |
| Undo | Ctrl+Z | Up to 32 recorded operations per session. Supports rename, new empty folders, regular paste and Recycle Bin actions when Windows provides a restore reference. |
| Open a terminal | Right-click or Ctrl+Alt+T | Windows Terminal in the current folder, with PowerShell fallback. |
| Check sync | Cloud column | Reads provider attributes. Blank means no recognized status. F5 refreshes. |
| Quick help | F1 | Localized shortcuts and size legend. |

**Limits.** Duplicate checks skip empty files, links, offline placeholders and repeated hard links. The scan is capped at 65,536 files, 8 MiB of paths, depth 128 and 4,096 result rows. Tags are per user, capped at 4,096 entries or 1 MiB per folder. A new file at an old path may inherit its color. Extraction depends on Windows archive codecs and is capped at 100,000 entries and 64 GiB. If you choose to open an archive in 7-Zip, its own limits apply.

**Before undoing a folder copy**, check its current contents. Undo can send newly added files in that copy to the Recycle Bin too. Archive operations, drag-and-drop and changes from other programs are outside the undo log.

| Paper theme | Gallery |
| --- | --- |
| ![Paper with a berry accent](docs/screenshots/Paper.png) | ![Gallery with sample landscapes](docs/screenshots/Galerie.png) |
| ![Space preview](docs/screenshots/Vorschau.png) | ![ZIP inspection](docs/screenshots/Archiv.png) |

## Thumbnails and gallery zoom

![A folder cover, the first PDF page, a video with its duration and photos](docs/screenshots/Thumbnails.png)

Open **… → Settings → Thumbnails** to enable [small photos in Details](docs/screenshots/DetailPhotos.png) or adjust the gallery. Veyndir looks for existing Windows thumbnails first. Folder covers show up to two photos. Ctrl+wheel sets the [tile size](docs/screenshots/Zoom.png) from 55% to 180% and remembers it across launches. Space opens a larger preview.

## Startup and memory

[Full comparison with Windows Explorer, Blood Explorer, Opah and VeinExplorer](metrics/comparison.md) · [Raw measurements](metrics/comparison-0.21.csv) · [Reproduce the test](metrics/comparison.md#repeat-the-test)

Veyndir 0.21.0 is written entirely in Blood. All of the application code, including Windows callbacks and COM interfaces, now builds without C sources. [Implementation and verification](docs/Blood.md)

Each cell compares 0.20.0 → 0.21.0. Times are medians from two series of 21 warm launches per folder and build on Windows 11. Private memory comes from a separate five-round test.

| Files | Responsive, first series | Responsive, repeat | Private MiB |
| --- | ---: | ---: | ---: |
| 100 | 81.5 → 84.3 ms | 157.1 → 144.4 ms | 3.56 → 3.57 |
| 2,000 | 83.7 → 84.7 ms | 132 → 166.2 ms | 3.72 → 3.75 |

Private memory rose by 0.01 MiB at 100 files and 0.03 MiB at 2,000 files. Startup at 100 files varied by series. At 2,000 files the new version responded more slowly in both series, by 1.0 and 34.2 ms. Background load varied substantially. [Large folders and filtering](metrics/comparison.md#large-folder-and-regex-filtering)

**Thumbnails.** Press Ctrl+G for the gallery and Ctrl+wheel to zoom. The gallery loads visible items in the background. Photos in Details are optional. The pixel cache is bounded at 10.89 MiB. A separate decoder can briefly use considerably more for a video or PDF. [Measured memory, formats and limits](metrics/comparison.md#thumbnail-memory)

The folder size scanner uses up to two low-priority workers, prioritizes visible items and retires workers after five idle seconds. In an [earlier 0.8 development test](metrics/README.md) with 20,000 files, enabling it added about **47 ms of process CPU time** and **0.54 MiB of sampled peak private memory** through initial completion. Actual costs depend on directory depth, storage and filesystem filters. A per-window cache holds complete totals for up to six directories with 128 slots each for at most two minutes. Since 0.9, subtree changes schedule a background refresh after the burst settles. Until then an earlier complete result can be displayed with ≈ for up to ten minutes. Estimates are excluded from totals, filters, sorting and storage analysis. Offline placeholders, links and inaccessible branches may be skipped. Hard links count per entry.

## Optional Windows integration

All integrations start off. The tour offers Win+E with a separate confirmation.

| Setting | What changes | How to stop |
| --- | --- | --- |
| Win+E | Tray helper uses a keyboard hook to redirect this shortcut. It does not record keystrokes. | Tray menu or Settings |
| File dialog helper | A button beside supported Windows Open, Save and folder pickers, or Ctrl+Alt+V. Up to eight files and 1,024 characters in multi-select Open dialogs. Confirm the handoff and finish in the original dialog. | Tray menu or Settings |
| Desktop workspace | A borderless Desktop folder view. Ctrl+Alt+D toggles it. The shell and taskbar stay in place. | Alt+F4 for this session, Settings to disable |
| Default for folders | Changes the per-user filesystem folder open command. Some apps use their own commands. | Restore via Settings before moving the folder |

The first three options share a per-user Startup shortcut, `Veyndir - Windows.lnk`. Only the first two use the tray helper. Windows startup policy can prevent launch. Conflicting hotkeys, elevated apps or custom dialogs may limit integration.

**Update or remove** by disabling integrations and optional session restore, quitting all windows and the tray helper, then replacing or deleting the extracted folder. Pins are stored in `%LOCALAPPDATA%\Veyndir-Orte.ini`, sessions in `%LOCALAPPDATA%\Veyndir-Sitzung.dat` and color tags, language, appearance and tour state under `HKCU\Software\Veyndir`. Retain them to keep your preferences. Avoid including private paths in public issues.

## Build from source

Use Windows x64, PowerShell 7.2+, Visual Studio 2022 Build Tools with MSVC x64 and a Windows SDK, and Windows tar. From the repository root run `pwsh -File scripts/build.ps1`. The script downloads and checks Blood 0.0.28, LLVM-MinGW 20261215 and bgrep 0.1.9, generates language tables, compiles, verifies the callback exports, runs Blood and regex tests and writes an unsigned ZIP and SHA-256 file under `dist`. Use a clean checkout for release builds. The [Windows workflow](.github/workflows/windows.yml) runs on main pushes, v-tags, pull requests and manual dispatch.

[Blood](https://github.com/anomalyco/blood) calls Windows directly. Run `./scripts/check-blood-only.ps1 -RequirePure` after the build to link a second executable in isolation. See [the implementation map and tests](docs/Blood.md) for details. To improve wording, edit [locales](locales) and preserve IDs, format specifiers and escapes. Run `./scripts/locales.ps1` to validate.

| Directory | Contents |
| --- | --- |
| [src](src) | Blood application code and Windows integration |
| [tests](tests) | Blood test programs and measurement probes |
| [assets](assets) | Application icon and Windows manifest |
| [scripts](scripts) | Build, localization, icon generation and benchmark scripts |
| [docs](docs) and [metrics](metrics) | User guide, screenshots, comparisons and raw results |

Third-party notices for Blood and bgrep ship under `licenses/Blood` and `tools` in the ZIP. No separate reuse license for Veyndir has been granted.
