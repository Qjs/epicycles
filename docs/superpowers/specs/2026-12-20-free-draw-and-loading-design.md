# Free Draw and More Ways to Load an Image: Design

Status: Draft 2026-12-20
Builds on: `2026-12-20-epicycles-design.md`

## Intent

Two ways to get a drawing into Epicycles beyond dropping a file from the desktop:

1. **Free draw.** Someone sketches a line with a mouse or finger and the circles redraw it. It should feel
   instant and playful, like the classic Fourier-drawing demos.
2. **Easier image loading.** Open a file with a picker, paste a copied image, or drag an image straight from
   another browser tab.

## Goals

- Free draw: **one stroke**. Press Draw, drag a line, release, and the circles start at once. (Chosen by the user
  over "several strokes + Animate button".)
- An Open image button (file picker), Ctrl/Cmd+V paste of a copied image, and dragging an image in from another tab.
- Everything that works for images keeps working for drawings: styles, circle count, speed, Copy link.

## Non-goals

- Several strokes, undo, or editing a stroke after it is drawn.
- Saving or exporting the sketch itself; the share link is the way to keep a drawing.
- Loading from a typed URL field.

## Anti-goals

- A drawing that the circles don't reproduce faithfully at the default 128 circles.
- A drag from another site that silently does nothing. If it can't load, say why and what to do instead.

## Approaches considered (loading)

- **Fetch the dragged link only:** most image hosts block other pages from reading their images (CORS), so it
  fails often. Rejected as the only path.
- **Picker + paste + best-effort link fetch (chosen):** paste works on any site ("Copy image", then Ctrl+V); the
  picker covers files; link fetch is a bonus with a helpful toast when blocked.
- **A proxy server to fetch any URL:** needs hosting and sends user images through a server. Rejected because the
  app promises images never leave the browser.

## Free draw

- **Entry:** a **Draw** button in the top bar (and the `D` key). It clears the circles and trail and shows a centred
  hint: "Draw one line. The circles start when you let go." Pressing Draw again at any time starts a new sketch.
- **Sketching:** a left-button or touch drag draws the stroke live in the current style's colours, with glow.
  Points are recorded in window pixels, skipping any closer than 2 px to the last kept point. Pressing Escape cancels
  and brings back the previous drawing.
- **Release:**
  - A stroke whose total length is under 40 px, or which has fewer than 8 points, is rejected. It shows the toast
    "Draw a longer line" and stays in draw mode.
  - Otherwise the stroke is normalised the same way as image paths (centred, scaled into [-1,1], y up), resampled
    to EPI_SAMPLES at equal arc length, transformed with the FFT, and shown at the current circle count (default
    128). Detail is disabled, as it is for links.
- **Closing the loop** (my call): the Fourier path is always a loop. If the stroke ends within 5% of the drawing's
  size of where it started, the closing segment is drawn, so a circle-ish doodle comes out closed. Otherwise the
  return leg is a pen-up (invisible), like the jumps between strokes in photos.
- **Core function:** a headless, unit-tested
  `EpiStatus epi_drawing_from_stroke(const EpiVec2 *pts, int n, EpiDrawing *out)` in `src/core/drawing.c`. It
  reuses `epi_path_resample` and `epi_fourier_circles`, and returns `EPI_ERR_NO_EDGES` for strokes that are too
  short (the app turns that into the toast).
- The UI hides the arms and circles while sketching. The mouse goes to ImGui first, so drawing never starts on the
  top bar.

## Loading

All three routes end in the existing drop job: decode with stb_image, then "Tracing...", then the pipeline.

- **Open image button** in the top bar, next to Draw.
  - **Web:** a hidden `<input type="file" accept="image/*">` in `web/shell.html`. On change it writes the file to
    `/tmp/filedrop/pick-<n>/<name>` and calls an exported C function `epi_web_open_path(const char *path)`, which
    starts the same job a drop does (the temp file is deleted after decoding, as for drops).
  - **Native:** `SDL_ShowOpenFileDialog` with an image filter (png, jpg, jpeg, gif, bmp).
- **Paste (Ctrl/Cmd+V):**
  - **Web:** a `paste` listener in `shell.html` takes the first `image/*` item from `clipboardData`, writes it to
    `/tmp/filedrop/paste-<n>/clip.png` and calls `epi_web_open_path`. If the paste holds no image it does nothing,
    so ImGui text fields keep normal paste.
  - **Native:** on Ctrl+V (when ImGui doesn't want the keyboard), if `SDL_HasClipboardData("image/png")`, decode
    `SDL_GetClipboardData` bytes from memory.
- **Drag from another tab:** SDL sends `SDL_EVENT_DROP_TEXT` with the image's address (http(s) or `data:`).
  - The app fetches it with `emscripten_fetch` (the C API; link flag `-sFETCH=1`) and decodes the bytes in memory
    (`epi_image_from_memory`).
  - If the fetch fails or the bytes don't decode, it shows the toast "That site won't share the image. Right-click
    it, Copy image, then press Ctrl+V here."
  - Text that isn't a URL is ignored.
  - Natively, a dropped URL just shows the same toast.
- The prompt subtitle gains a line: "Or press Ctrl+V to paste, or click Open image."

## JavaScript

The original spec said "avoid JavaScript if possible". Here it isn't possible: SDL 3.2's web port has no file
dialog and no image clipboard. The JavaScript is kept to two small listeners in `web/shell.html` (the file input and
paste), about 30 lines, each handing a MEMFS path to one exported C function. All logic stays in C. Add
`_epi_web_open_path` to `EXPORTED_FUNCTIONS`.

## Testing

- **Unit tests** for `epi_drawing_from_stroke`:
  - A circle stroke reproduces itself at 128 circles (max error < 1% of size), with no pen-up.
  - An open "S" stroke has one pen-up covering the return leg.
  - A stroke under 40 px or 8 points gives `EPI_ERR_NO_EDGES`.
  - Duplicate and near-duplicate points don't break resampling.
- **In the browser:** draw a circle, an open squiggle and a tiny tap; open via the picker; paste an image; drag an
  image from a CORS-friendly page (Wikimedia) and from a blocking one (toast); share a drawing's link.

## Left to the builder

The exact Draw and Open button styling (they follow the top bar groups), the stroke's live line width, and how
`epi_web_open_path` reaches the App (a static pointer set in `app_create` is fine).
