# vibeproject/qt — Qt "Hello, World!": a resizable window with centered text

The Qt equivalent of `../simple_windows_window`. One file (`src/main.cpp`) plus a
two-purpose CMake file. Everything the Win32 version did by hand (register a
class, pump messages, reposition on resize) is done for you by three Qt classes:
`QWidget`, `QLabel`, and one layout.

## Build (fresh machine, Linux or Windows)

Needs: Qt6, CMake, a C/C++ compiler, and Perl — Perl is only used by
`libs/aom` to generate its constant tables (Windows: `winget install ActiveState.Perl`).
The "Video tools" Encode button shells out to `ffmpeg`, so it must be on PATH
(Windows: `winget install Gyan.FFmpeg`) — without it, encodes fail and their
partial output is removed.

Qt must include the multimedia modules: `CMakeLists.txt` links
`Qt6::Widgets`, `Qt6::Multimedia`, and `Qt6::MultimediaWidgets`. On Windows
that means checking **Multimedia** (and **Multimedia Widgets**, if your
installer lists it separately) when installing Qt 6 — a base-only Qt fails at
configure time.

    git clone <this repo> qt && cd qt
    git submodule update --init --recursive
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build

The WebP/AVIF decoders are built from the submodules in `libs/` and linked
statically into the exe — nothing to install or copy next to the binary; only
Qt's own libraries stay dynamic.

## Why the code looks the way it does

1. **`QApplication app(argc, argv);` must come first.** Like the Win32 loop,
   one object per process owns all events. `app.exec()` at the end *is* the
   message loop (`GetMessage` + dispatch, replaced by one call).
2. **`QWidget window;` (no parent) *is* a window on screen.** In Win32 you
   needed `RegisterClassExW` + `CreateWindowExW`; here the constructor does
   both. It is resizable by default — `WS_THICKFRAME` is just how windows
   work in Qt, there is no flag to enable it.
3. **`QLabel *label = new QLabel("Hello, World!", &window);`** — the text is a
   widget with a parent pointer; the parent owns it (deleted automatically).
4. **The layout is what replaces `WM_SIZE`.** `addStretch()` above and below
   the label are invisible springs that absorb all extra space. When you drag
   an edge, Qt re-runs the layout and the label ends up centered at every
   size — no handler, no math, no repaint bookkeeping. (`hello_run_resized.png`
   is this exact behavior.)
5. **`window.show();`** maps the window; **`return app.exec();`** blocks until
   a window closes, then everything unwinds and the process ends.

Compared to `../simple_windows_window`, one-to-one:

| Win32 you wrote yourself | Qt object that does it |
| ------------------------- | ---------------------- |
| `RegisterClassExW` + `WndProc` | `QWidget` (handlers become method overrides) |
| `GetMessage` loop            | `app.exec()`          |
| `WM_SIZE` handling           | the layout system     |
| `-mwindows` / subsystem      | `WIN32` in `qt_add_executable` |