<p align="center"><img src="Veyndir.png" width="104" alt="Veyndir folder icon"></p>

# Veyndir

A small, keyboard-friendly Windows 11 x64 file manager by Kveik Studio. Jump straight to a folder, see where the space went and gather files from several tabs before deciding where to put them.

[Download the unsigned ZIP](https://github.com/kveikstudio/Veyndir/releases/latest) · [Deutsches Handbuch](docs/Handbuch.md) · [Builds](https://github.com/kveikstudio/Veyndir/actions/workflows/windows.yml) · [Report a bug](https://github.com/kveikstudio/Veyndir/issues)

![Midnight theme with violet accents, color tags and folder sizes](docs/screenshots/Midnight.png)

## First launch

1. Download the Windows x64 ZIP and matching `.sha256` file from the same release. The app is **unsigned**. Windows may show an unknown-publisher warning. Check the source and verify the checksum before running it. A matching checksum checks file integrity only.
2. Extract the entire ZIP into a stable, user-writable folder. Keep `tools` next to `Veyndir.exe` for text search. Run the EXE as a normal user.
3. Try the three-step tour. Type a few letters, press Enter, then try **Ctrl+Space** on the sample file. Pick an appearance and finish, or skip the tour. Reopen it from **… → Getting started**.

```powershell
Get-FileHash .\Veyndir-0.9.0-windows-x64-unsigned.zip -Algorithm SHA256
Get-Content .\Veyndir-0.9.0-windows-x64-unsigned.zip.sha256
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
| Match a pattern | Ctrl+F, then `re:^IMG_\d{4}\.(jpg\|png)<p align="center"><img src="Veyndir.png" width="104" alt="Veyndir folder icon"></p>

# Veyndir

A small, keyboard-friendly Windows 11 x64 file manager by Kveik Studio. Jump straight to a folder, see where the space went and gather files from several tabs before deciding where to put them.

[Download the unsigned ZIP](https://github.com/kveikstudio/Veyndir/releases/latest) · [Deutsches Handbuch](docs/Handbuch.md) · [Builds](https://github.com/kveikstudio/Veyndir/actions/workflows/windows.yml) · [Report a bug](https://github.com/kveikstudio/Veyndir/issues)

![Midnight theme with violet accents, color tags and folder sizes](docs/screenshots/Midnight.png)

## First launch

1. Download the Windows x64 ZIP and matching `.sha256` file from the same release. The app is **unsigned**. Windows may show an unknown-publisher warning. Check the source and verify the checksum before running it. A matching checksum checks file integrity only.
2. Extract the entire ZIP into a stable, user-writable folder. Keep `tools` next to `Veyndir.exe` for text search. Run the EXE as a normal user.
3. Try the three-step tour. Type a few letters, press Enter, then try **Ctrl+Space** on the sample file. Pick an appearance and finish, or skip the tour. Reopen it from **… → Getting started**.

```powershell
Get-FileHash .\Veyndir-0.9.0-windows-x64-unsigned.zip -Algorithm SHA256
Get-Content .\Veyndir-0.9.0-windows-x64-unsigned.zip.sha256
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
 | Case-insensitive file and folder name matching, also in deep search. Supports groups, alternatives, classes and bounded repeats. No backreferences or lookaround. |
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

| Light mode | Gallery |
| --- | --- |
| ![Paper with a berry accent](docs/screenshots/Paper.png) | ![Gallery with sample landscapes](docs/screenshots/Galerie.png) |
| ![Space preview](docs/screenshots/Vorschau.png) | ![ZIP inspection](docs/screenshots/Archiv.png) |

## Previous measurements for 0.8.0

In a rotating Windows test, Veyndir reached a responding window in **141 ms** with 100 files and **163 ms** with 2,000. VeinExplorer was the next quickest at 200 and 208 ms. An extra window in the existing Windows shell added the least private memory. Response timing stops before background work finishes.

[See all five file managers, feature differences, Windows launch modes and raw results](metrics/comparison.md)

### Standalone measurements

Local 0.8.0 build, Windows 11 build 26300, AMD Ryzen AI Max+ 395. The executable is **616 KiB**. Each row is the median of five warm launches after one warm-up, opening a flat folder of empty files. Background load varies. These numbers describe one machine.

| Files | Visible | Responding | Private bytes | Working set |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 71.4 ms | 88.5 ms | 5.34 MiB | 24.59 MiB |
| 2,000 | 115.3 ms | 142.7 ms | 5.49 MiB | 24.75 MiB |

### Downloadable release

The [v0.8.0 ZIP](https://github.com/kveikstudio/Veyndir/releases/tag/v0.8.0) from [GitHub Actions](https://github.com/kveikstudio/Veyndir/actions/runs/52950909522) was measured separately on the same PC. Five warm runs per folder, same method. The executables have the same size and differ at the binary level. These runs happened at different times under varying load, so timing differences cannot be attributed to the compiler alone.

| Files | Visible | Responding | Private bytes | Working set |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 120.0 ms | 159.1 ms | 5.33 MiB | 24.52 MiB |
| 2,000 | 185.3 ms | 229.0 ms | 5.47 MiB | 24.67 MiB |

[Release runs](metrics/release-0.8.0.csv) · [Local runs](metrics/windows.csv) · [How to reproduce](metrics/README.md) · [Folder scan data](metrics/scan.csv)

The folder size scanner uses up to two low-priority workers, prioritizes visible items and retires workers after five idle seconds. On a separate 20,000-file fixture, enabling it added about **47 ms of process CPU time** and **0.54 MiB of sampled peak private memory** through initial completion. Actual costs depend on directory depth, storage and filesystem filters. A per-window cache holds complete totals for up to six directories with 128 slots each for at most two minutes. In 0.9, subtree changes schedule a background refresh after the burst settles. Until then an earlier complete result can be displayed with ≈ for up to ten minutes. Estimates are excluded from totals, filters, sorting and storage analysis. Offline placeholders, links and inaccessible branches may be skipped. Hard links count per entry.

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

Use Windows x64, PowerShell 7.2+, Visual Studio 2022 Build Tools with MSVC x64 and a Windows SDK, and Windows tar. From the repository root run `pwsh -File scripts/build.ps1`. The script downloads and checks Blood 0.0.28, LLVM-MinGW 20261215 and bgrep 0.1.9, generates language tables, compiles, runs shortcut, startup and regex tests and writes an unsigned ZIP and SHA-256 file under `dist`. Use a clean checkout for release builds. The [Windows workflow](.github/workflows/windows.yml) runs on main pushes, v-tags, pull requests and manual dispatch.

[Blood](https://github.com/anomalyco/blood) handles navigation, tabs, traversal, ranking and filtering in [src](src). [native.c](native.c) and the C headers implement the Windows interface, shell, previews and background I/O. To improve wording, edit [locales](locales) and preserve IDs, format specifiers and escapes. Run `./scripts/locales.ps1` to validate.

Third-party notices for Blood and bgrep ship under `licenses/Blood` and `tools` in the ZIP. No separate reuse license for Veyndir has been granted.
