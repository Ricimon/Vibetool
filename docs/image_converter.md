# Image converter

Drop an image in, look at it, and save it out: PNG or JPG, written next to the original.

![The page with nothing loaded](screenshots/image-converter-empty.png)

* **Load** — drag a file onto the page (a blue border shows around the page while you
  hover), or type/paste its path into the box ("Drag a file here"). Typing is the same
  code path as dropping: the box keeps the preview in sync whenever it changes.
* **Preview** — what loads is shown letterboxed in a 400x225 box, aspect kept. The
  full-size original is kept aside for "Save as PNG".
* **Formats** — anything your Qt installation can open (PNG, JPG, ...) plus **WebP and
  AVIF**, which the app decodes itself with bundled open-source libraries, so no system
  install of them is needed.
* **Save as PNG** — writes `<same name>.png` in the input file's directory, at the
  image's own size.
* **Save as JPG** — writes `<same name>.jpg`, but exactly what the preview box shows,
  at preview size.
* Neither save ever overwrites: if the target file already exists, a red "File already
  exists" line appears under the buttons instead. Both buttons stay disabled until an
  image is actually loaded; a path that names no decodable image clears the preview and
  disables them again.

![The page with an image loaded](screenshots/image-converter-loaded.png)
