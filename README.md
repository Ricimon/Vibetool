# vibeproject/qt — Qt "Hello, World!": a resizable window with centered text

The Qt equivalent of `../simple_windows_window`. One file (`main.cpp`) plus a
two-purpose CMake file. Everything the Win32 version did by hand (register a
class, pump messages, reposition on resize) is done for you by three Qt classes:
`QWidget`, `QLabel`, and one layout.

## Files

| File                    | What it is                                  |
| ----------------------- | ------------------------------------------ |
| `main.cpp`              | The whole program, commented line by line |
| `CMakeLists.txt`        | Find Qt6, build the `hello` executable    |
| `build/hello`           | Already built here (cross-built on Linux; see bottom) |
| `hello_run.png`         | Screenshot: window at 400x300             |
| `hello_run_resized.png` | Screenshot: same window resized to 900x600 — text still centered |

## Run it (on Windows)

Make sure Qt 6 and CMake are installed and on your PATH, then in this folder:

```bat
cmake -B build -DCMAKE_PREFIX_PATH=C:\Qt\<qt6-root>
cmake --build build --config Release
:: (Qt's CMake integration usually copies the DLLs itself as a post-build
::  step; if they are missing next to the exe, run this once. With -G Ninja
::  the exe is at build\hello.exe instead of build\Release\hello.exe.)
C:\Qt\<qt6-root>\msvc2022_64\bin\windeployqt.exe build\Release\hello.exe
build\Release\hello.exe
```

(Official Qt installer, or `scoop install qt`. The `CMAKE_PREFIX_PATH` is the
folder that contains your Qt version, e.g. `C:\Qt\6.9.0\msvc2022_64`.)

Drag an edge: the window resizes and the text stays centered — you never write
a single line of resize code. Click X (the window manager draws it): the
process exits.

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

## Suggested next exercises (in order)

1. Change the title, the start size, the font size of the label.
2. Add a second `QLabel` below the first (the layout takes care of it).
3. Add a `QPushButton`; connect its `clicked` signal to a lambda that changes
   the label's text (`QObject::connect(...)` — the Qt replacement for
   callbacks). That's ~10 lines in the same file.
4. Make the background blue with one line of CSS:
   `window.setStyleSheet("background: #223;");`

## Cross-building in this Linux container (how `build/hello` was made)

The container has no system Qt, so Qt 6.4.2 was extracted from the official
Debian bookworm `.deb` packages into `~/.local/qt6` (headers under
`usr/include`, libraries + CMake config under `usr/lib/x86_64-linux-gnu`), and
built with the Miniforge toolchain in `~/.local/miniforge3` (cmake, ninja,
g++). A container-local CMake toolchain file (`/tmp/qt-toolchain.cmake`) adds
`--allow-shlib-undefined`, because this environment's linker is stricter than
a normal distro's about Qt's own shared libraries.

```sh
source ~/.local/env.sh
export PATH="$HOME/.local/miniforge3/bin:$PATH"
Q=~/.local/qt6; P=$Q/usr/lib/x86_64-linux-gnu
DIRS="-DQt6_DIR=$P/cmake/Qt6"
for t in Core Gui Widgets DBus; do DIRS="$DIRS -DQt6${t}Tools_DIR=$P/cmake/Qt6${t}Tools"; done
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release $DIRS \
  -DCMAKE_TOOLCHAIN_FILE=/tmp/qt-toolchain.cmake
cmake --build build
# run it headless:
export DISPLAY=:99 LD_LIBRARY_PATH="$P:$Q/lib/x86_64-linux-gnu" \
  QT_QPA_PLATFORM=xcb QT_PLUGIN_PATH=$P/qt6/plugins \
  FONTCONFIG_FILE=~/.local/chromium/fonts.conf
./build/hello
```

The exe links against the extracted prefix; on a normal machine (Windows or
Linux with Qt installed) plain `cmake -B build && cmake --build build` is all
you need.
