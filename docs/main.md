# Vibetool

One window, four tools. Vibetool is a small Qt 6 desktop app: a single resizable
window whose home page holds one square button per tool in the top-left corner.

![The home page](screenshots/home.png)

* **Image converter** — preview an image and save it as PNG or JPG (`image_converter.md`).
* **Video tools** — load a video, pick the output resolution (and optionally a crop), encode H.264/AV1 (`video_tools.md`).
* **Google Translate** — translate typed text between languages, with phonetic readings for CJK scripts (`google_translate.md`).
* **Number tools** — convert between hexadecimal and decimal, live as you type (`number_tools.md`).

Each button opens its sub-page; the "Home" button in the top bar goes back (sub-pages
are created when their button opens them and torn down on the way back). The pin button
(top right) toggles always-on-top, and dragging anywhere on the window moves it.

Built with Qt 6 (Widgets + Multimedia), CMake + Ninja; the app font (Roboto) is embedded
in the exe, and the Video tools Encode buttons shell out to `ffmpeg`, which must be on
PATH. The project started as a "Hello, World" — see `hello_world.md` for what that was
and how the build is set up.
