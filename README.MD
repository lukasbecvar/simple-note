# Simple Note
A minimalist Markdown notes app for Linux and Windows. Open it, pick a note, write, close it.
Your notes stay as plain `.md` files in a folder you choose: no account, no cloud, no database.
- **Visual editor.** You see formatted text, not Markdown syntax. The file on disk is clean GitHub Flavored Markdown.
- **Plain files.** Notes and folders map 1:1 to files and folders. Other editors, sync tools and Git all work alongside.
- **Safe saving.** Notes are saved automatically and written atomically (temporary file, then rename). If another
  program changes the open note, Simple Note reloads it, or asks you what to do if you have unsaved edits.
- **Small and native.** C++20 with its own user interface, without Qt, Electron or a web view.

## Preview
![preview](.github/assets/preview.png)

## Features
| Area | What you get |
|---|---|
| Formatting | Headings H1–H6, bold, italic, underline (`<u>`), strikethrough, inline code, code blocks, quotes, separators, links |
| Lists | Bulleted, numbered and checklists, nested with Tab / Shift+Tab, clickable checkboxes |
| Typing shortcuts | `# ` heading, `- ` list, `1. ` numbered list, `[ ] ` checklist, `> ` quote, ` ``` ` + Enter code block, `---` + Enter separator |
| Files | VS Code style tree with folders, create (also by double clicking the empty sidebar area), rename (inline or by editing the title), delete (to the trash), search by file name |
| Pinned notes | Pin a note (pin button on the row or in the editor header, context menu, Ctrl+Shift+P) to list it at the top of the sidebar. Press and hold a pinned note and drag it to change the order (or Alt+↑ / Alt+↓, "Move up" / "Move down" in the context menu). The "Pinned", "My notes" and "Other files" sections fold away with a click on their header. |
| Files from elsewhere | Open any `.md` / `.txt` file (Ctrl+O, drag and drop onto the window, or `simple-note file.md`). It is listed under "Other files" below your notes and edited where it is, never copied into the notes folder. "Remove from list" leaves the file untouched. |
| Plain text | `.txt` notes are listed too and edited as plain text, saved exactly as typed (Ctrl+Alt+N or "New text file"). Renaming a note to `name.txt` or `name.md` switches its type. |
| Preservation | Constructs the editor does not edit (tables, HTML, footnotes, images, link definitions) are kept verbatim. A note is only rewritten after you change it. Line endings (LF/CRLF) and a UTF-8 BOM are preserved. |
| Window | Custom title bar and frame, resizable sidebar, dark theme, custom context menus drawn inside the window, interface size from 90 % to 175 % (Settings) |

### Keyboard shortcuts
| Shortcut | Action |
|---|---|
| Ctrl+N / Ctrl+Shift+N | New note / new folder |
| Ctrl+Alt+N | New plain text note (`.txt`) |
| Ctrl+F (or Ctrl+P) | Search notes |
| Ctrl+O | Open a Markdown or text file from anywhere |
| Ctrl+Shift+P | Pin / unpin the open note |
| Alt+↑ / Alt+↓ | Move the selected pinned note up / down in the sidebar |
| F2 | Rename the open note |
| Ctrl+B / I / U | Bold / italic / underline |
| Ctrl+Shift+X, Ctrl+E | Strikethrough, inline code |
| Ctrl+1 … Ctrl+6, Ctrl+0 | Heading level, normal text |
| Ctrl+Shift+8 / 7 / 9 | Bulleted / numbered list / checklist |
| Ctrl+Shift+Q, Ctrl+Shift+C | Quote, code block |
| Ctrl+, | Settings |
| Ctrl+K | Add or edit a link (Ctrl+click opens a link; links to `Other note.md` open that note) |
| Ctrl+\\ | Toggle the sidebar |
| Ctrl+S | Save now (saving is automatic anyway) |

## Building
Requirements: CMake 3.21+ and a C++20 compiler (GCC 12+, Clang 15+, MSVC 2022). On Linux also the development files of
FreeType, HarfBuzz and Fontconfig. CMake downloads and builds cmark-gfm, and also SDL3 and Catch2 when the system does not have them.
### Linux
`build.sh` builds a native binary against the system libraries. When the host does not have their development files,
it builds inside Docker (`docker/debian.Dockerfile`, Ubuntu 26.04), so nothing has to be installed on the host:
```sh
./build.sh                 # Release build + tests  ->  build/src/simple-note
./build/src/simple-note
```
Or just `./start.sh`: it builds the app when `build/src/simple-note` does not exist yet and starts it
(`./start.sh --rebuild` builds again first; arguments after `--` go to the app).
Common options:
```sh
./build.sh --clean         # remove the build directory first
./build.sh --no-tests      # do not build the tests
./build.sh --skip-tests    # build the tests but do not run them
./build.sh --werror        # warnings are errors (as in CI)
./build.sh --docker        # force the Docker build (--local forces the host)
./build.sh -t Debug -j 2
./build.sh --help
```
`./clean.sh` removes `build/` and the package build directories (`--all` also removes `dist/`).
### Packages (DEB / RPM)
```sh
./package.sh --docker -p DEB            # Ubuntu 26.04 image -> dist/simple-note_<version>_amd64.deb
./package.sh --docker -p RPM            # Fedora image       -> dist/simple-note-<version>-1.x86_64.rpm
./package.sh --docker --version 1.0.0   # both
```
The packages are built for the architecture of the machine.
The packages use the distribution's SDL3, FreeType, HarfBuzz and Fontconfig.
### Windows
From a Developer PowerShell with Visual Studio 2022, all libraries are downloaded and linked statically:
```powershell
cmake --preset windows-release
cmake --build --preset windows-release
ctest --preset windows-release
```
### Command line options
Mainly for development and automated checks:
```
--config <file>       use a separate settings file
--notes-dir <dir>     use this notes folder
--open <note>         open a note (path relative to the notes folder)
--screenshot <file>   save a screenshot of the window and quit
```
For example, `simple-note --config /tmp/s.ini --notes-dir ~/notes --screenshot shot.png`. A screenshot needs no display.

## Architecture
```
src/
  base/        Signals, event loop with timers, UTF-8 text, log.
  markdown/    Markdown <-> flat document model (cmark-gfm parser, own serializer).
  notes/       Note files and folders: atomic writes, scanning, create/rename/move/delete (std::filesystem),
               plus the sidebar list model.
  editor/      Text document with undo, HTML for the clipboard and the EditorController (formatting commands).
  filesystem/  Watches the notes folder and the open note for external changes.
  settings/    INI file with the settings.
  core/        AppController (ties everything together: autosave, conflicts) and application start-up.
  graphics/    Software renderer: canvas, icons, fonts (FreeType) and text layout (HarfBuzz).
  ui/          Widgets, editor view, sidebar, dialogs and the main window. Knows nothing about the windowing system.
  platform/    Paths, trash and the SDL3 window (input, clipboard, system dialogs).
tests/         Catch2 tests, including end-to-end tests that type into the main window without a display.
```
The editor keeps the note as a list of blocks. Each block stores its *meaning* (heading level, list kind and level,
quote depth, checklist state, …) and its styled text, and all visual formatting is derived from that. Saving serializes
the blocks, so whatever is on screen maps directly to clean Markdown.
The interface is drawn into a bitmap and reaches the system through the small `ui::Host` interface, which keeps the
path open for another front end.

## Releases
Creating a GitHub release (e.g. tag `v1.0.0`) runs five workflows, each of which builds, tests and attaches
its files and their `.sha256` checksums to the release. The Linux ones run for x86_64 and ARM (aarch64). They can also be started by hand (workflow dispatch)
and then only upload the files as workflow artifacts.
| Workflow | Output |
|---|---|
| `distribute-release-debian.yml` | `.deb` (Ubuntu 26.04, via `package.sh`) |
| `distribute-release-fedora.yml` | `.rpm` (Fedora, via `package.sh`) |
| `distribute-release-linux.yml` | Single executable without installation, needs glibc 2.35+, FreeType, HarfBuzz and Fontconfig |
| `distribute-release-appimage.yml` | AppImage (built only here, never locally) |
| `distribute-release-windows.yml` | ZIP with the application and the Visual C++ runtime |
`tests.yml` builds and tests every push on Linux x86_64 and ARM (`./build.sh --docker --werror`) and Windows.

## License
To be decided.
