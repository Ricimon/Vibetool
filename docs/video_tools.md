# Video tools

Pick a video, preview it, choose what comes out, and encode it with `ffmpeg` —
H.264 or AV1.

![The page before a video is loaded](screenshots/video-tools-idle.png)

* **Load** — drag an `.mp4` onto the page (or type/paste its path into the "Drag a file
  here" box). It starts playing in the preview, muted and looping; a stats line reports
  size, resolution, and length.
* **Preview** — letterboxed in its area, aspect kept. The frames are painted by the app
  itself rather than by Qt's video widget: on Windows a GPU video surface would bypass
  widget compositing and erase anything drawn over it, so the app draws the frames from
  the player directly.
* **Resolution** — width and height spin boxes plus 100% / 75% / 50% / 25% buttons that
  set both from the source video's size.
* **Crop** — a toggle button (off by default) that switches on a centered crop to the
  aspect ratio you type in the W:H fields, with 16:9 and 1:1 preset buttons. Turning it
  on auto-fills the fields with the video's own reduced aspect; toggling it off resets
  them (0:0 with no video). The green lines over the preview mark what a centered crop
  at that ratio keeps — drawn outside the crop area, clipped to the letterboxed frame.
  Both encodes apply the crop after scaling.
* **CRF** — a quality field per encode: the labels show the defaults the fields fall
  back to when left blank ((default 23) for H.264, (default 32) for AV1).
* **Encode H.264 / Encode AV1** — shell out to `ffmpeg`; while one runs, a progress bar
  with an "X" cancel button appears (cancel kills `ffmpeg` and removes the partial
  output). The file is written as `<name>_<W>x<H>_crf<N>.mp4` next to the source and is
  never overwritten — if it exists, a red line under the buttons says so. Finished
  encodes are listed beneath the page.

![Crop switched on at 16:9 over live video](screenshots/video-tools-crop.png)

`ffmpeg` must be on PATH for the encode buttons; without it, encodes fail and their
partial output is removed.
