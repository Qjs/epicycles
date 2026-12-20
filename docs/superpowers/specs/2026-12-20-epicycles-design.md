# Epicycles — Design

Date: 2026-12-20
Status: Approved 2026-12-20

## Intent

A fun, shareable web toy. Drop any image onto the page; it is turned into
line art and redrawn by a chain of spinning circles (epicycles: a truncated
complex Fourier series of one closed path). Anyone can pick how many circles
to use and watch the drawing sharpen, read a short "how it works", and copy a
link that recreates the exact drawing on someone else's screen without the
image.

It is a hobby project, built the same way as the author's other C + SDL3 +
ImGui WebAssembly projects, and published at `https://qjs.github.io/epicycles/`.

## Goals

- Drop any image (photo, logo, sketch) onto the page and get an epicycle
  animation of its edges, with no upload anywhere: all work happens in the
  browser.
- The drawing is the star. Visuals should feel fun and exciting, with real
  glow, and not look like a default ImGui debug window.
- Three styles: **Neon** (glowing, dark background), **Rainbow** (hue runs
  along the path, soft halos, dark background), **Ink** (black pen on white
  paper, no glow).
- A quick dropdown to change the number of circles, applied instantly.
- A "How it works" panel explaining the idea in plain words.
- A share link: the circles currently shown (plus style) are encoded in the
  URL; opening the link redraws that drawing immediately.

## Non-goals

- A file-picker button (needs JavaScript; drag and drop only).
- Exporting video or GIFs.
- Hand-editing the path, multiple pens, or multiple drawings at once.
- Any server: the site is static files on GitHub Pages.
- Particle effects at the pen (sparkles, fire, ...). Not built now, but the
  pen-effect hook below must exist so they can be added later without
  touching the scene code.
- Tuning for phones. It should load and play on mobile, but drag and drop
  and layout are designed for desktop.

## Anti-goals (failure even if it technically works)

- Looks like stock ImGui windows over a black canvas.
- Needs a separate JavaScript file or hand-written JS beyond the two one-line
  calls described under Sharing.
- Photos come out as an unreadable scribble at the default settings.
- The page is empty and confusing on first visit.

## Constraints

- **Language and libraries:** C17 for all code except the cimgui wrapper
  sources that ship with cimgui. UI uses the **cimgui C API** (`igBegin`,
  `igCombo`, ...), not ImGui C++. SDL3 for window, events, drag and drop and
  clipboard. OpenGL ES 3 / WebGL2 for rendering. stb_image for decoding.
- **Builds:** Web (Emscripten, WebGL2) is the product. A native Linux build
  (SDL3 + OpenGL 3.3 core) exists for fast iteration and debugging.
- **Pattern:** follow `../Trebuchet`: pinned git submodules under
  `external/`, a headless core library tested with Unity through CTest, a thin
  app on top, a custom `web/shell.html`, a GitHub Pages workflow, a warnings
  helper (copy of `TrebWarnings.cmake`) and embedded fonts (copy of
  `TrebEmbed.cmake`).
- **No JavaScript glue.** Dropped files come through SDL3's own Emscripten
  support: SDL writes the file to the in-memory filesystem under
  `/tmp/filedrop/<n>/<name>` and sends `SDL_EVENT_DROP_FILE` with that path
  (see `SDL_emscriptenevents.c`). It also sends `SDL_EVENT_DROP_BEGIN`,
  `SDL_EVENT_DROP_POSITION` and `SDL_EVENT_DROP_COMPLETE`, which drive the
  hover effect.

## Approaches considered (rendering)

| | Approach | Trade-off |
|-|----------|-----------|
| A | Everything through ImGui draw lists | Least code; glow only faked with stacked lines; long trails redrawn every frame. Neon looks flat. |
| B | SDL_Renderer (GravityBoost style) | Persistent trail texture and additive blending; no blur, so glow is still faked. |
| **C** | **OpenGL ES3 / WebGL2 (Trebuchet style)** | **Chosen.** Persistent, fading trail plus a small blur pass gives real glow. Most work, but only two small shaders. |

Chosen: **C**, because real glow is what makes Neon and Rainbow exciting.
Trebuchet proves SDL3 + WebGL2 + ImGui's OpenGL3 backend in the browser, but
it calls ImGui from C++; the cimgui C backend layer (`cimgui_impl.cpp`) on
Emscripten is new here (see Risks and the first spike).

## Repository layout

```
Epicycles/
  CMakeLists.txt
  README.md   LICENSE (MIT)
  cmake/  EpiWarnings.cmake  EpiEmbed.cmake
  external/  cimgui (with imgui)  stb  Unity
  web/shell.html
  .github/workflows/pages.yml
  src/
    core/      image.c        decode + grayscale + downscale (stb_image)
               edges.c        blur, Sobel, thinning, threshold
               trace.c        edge pixels -> chains -> one ordered path
               path.c         normalize, resample to equal arc length
               fourier.c      FFT, coefficient sort, evaluate arms at t
               share.c        encode/decode coefficients <-> base64url
               demo.c         built-in demo path
    app.c/.h   SDL setup, event loop, state machine
    main.c     native loop / emscripten_set_main_loop_arg (as Trebuchet)
    render/    gl.c (loader as Trebuchet), trail.c, bloom.c, scene.c,
               effects.c (pen-effect hook, "None" only)
    ui/        ui.c (cimgui C API), theme.c (styles, fonts)
    platform/  web.c (location hash, history, clipboard URL)
  tests/       Unity tests for every core/*.c
```

`epi_core` (everything in `src/core`) links only libm and stb_image: no SDL,
no GL, so it runs headless in tests.

## How an image becomes circles (core pipeline)

1. **Decode** with stb_image (PNG, JPEG, GIF first frame, BMP, ...), convert
   to grayscale, downscale so the long side is at most 512 px.
2. **Blur** (small Gaussian) then **Sobel** gradient magnitude and direction.
3. **Thin** with non-maximum suppression, then **threshold**. The *Detail*
   slider sets the threshold: lower keeps more edges.
4. **Trace** 8-connected edge pixels into chains. Drop chains shorter than a
   minimum length (also tied to Detail) so noise does not become scribble.
5. **Order** the chains into one tour: start from the longest chain, then
   repeatedly jump to the nearest unused chain end (either end, flipping the
   chain if needed). Each jump is recorded as a **pen-up range**.
6. **Normalize** the path: center it and scale it to fit a unit box, so the
   result does not depend on canvas or image size.
7. **Resample** to `S = 4096` points at equal arc length, closing the loop
   back to the start (that last segment is also a pen-up range). Pen-up
   ranges are stored as sample-index intervals.
8. **FFT** the `S` complex samples. Each output bin `k` (frequencies
   `-S/2 .. S/2-1`) is one circle: radius `|c_k|`, start angle `arg c_k`,
   spin speed `k`. Sort circles by radius, largest first.
9. Showing `N` circles means summing the first `N` of that sorted list.
   Changing `N` never re-runs steps 1–8.

Steps 1–8 run when an image is dropped and again when the Detail slider is
released (not while dragging). If they take longer than one frame, show a
short "Tracing..." state; no threads (keeps the web build simple).

## The scene (rendering)

- **Arms and circles:** for the current time `t` in `[0, 1)`, draw each
  circle (thin, faint ring) and its arm (a line from center to the next
  center), chained in sorted order. The tip of the last arm is the pen.
- **Trail:** the pen's path is drawn into a persistent off-screen texture.
  Each frame the texture is faded a little, tuned so the whole drawing is
  visible near the end of one loop and older strokes fade as the next loop
  begins. Pen-up ranges are drawn very faint (Neon/Rainbow) or not at all
  (Ink), so jumps between strokes do not dominate.
- **Glow (Neon, Rainbow):** the bright layer (trail + pen + arms) is
  downsampled to half size, blurred with a separable Gaussian, and added back
  over the sharp image. Ink skips this pass.
- **Styles:**
  - *Neon:* near-black background, cyan/magenta trail, white-hot pen, faint
    violet circles.
  - *Rainbow:* near-black background, trail hue = position along the path
    (`t`), so the finished drawing is a full rainbow loop.
  - *Ink:* off-white paper, near-black trail with slight width variation,
    pale gray circles, no glow.
- **Speed:** one loop takes about 10 seconds by default; a Speed slider
  scales it. Play/pause with the space bar or a button.
- The view fits the drawing to the window with a margin and follows window
  resizes (`SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED`, HiDPI aware).

### Pen-effect hook (for later particle effects)

Effects such as sparkles or fire trailing the pen are future work. The first
version only builds the seam for them, with a single built-in "None" effect:

```c
typedef struct PenState {
    float x, y;          /* pen position, scene units */
    float vx, vy;        /* pen velocity, scene units per second */
    float t;             /* loop phase in [0, 1) */
    bool  pen_down;      /* false inside a pen-up range */
    float r, g, b, a;    /* current trail color (style-dependent) */
} PenState;

typedef struct PenEffect {
    const char *name;                                    /* shown in UI later */
    void *(*create)(void);
    void  (*destroy)(void *self);
    void  (*reset)(void *self);                          /* new drawing / trail cleared */
    void  (*update)(void *self, const PenState *pen, float dt);
    void  (*draw)(void *self, const EffectDrawContext *ctx);
} PenEffect;
```

- Lives in `src/render/effects.c/.h` with a small registry (array of
  `PenEffect`) and the active effect index; only "None" is registered.
- The scene calls `update` once per frame with the pen state and `draw`
  inside the **bright layer**, before the glow pass, so effects glow in Neon
  and Rainbow automatically. `reset` is called wherever the trail is
  cleared.
- `EffectDrawContext` gives effects what they need to draw without knowing
  scene internals: the scene-to-clip transform, the current style, and a
  shared batched point/quad sprite drawer (additive blending) that
  `render/` provides. The sprite drawer can be minimal in v1 since nothing
  uses it yet, but its interface is part of this seam.
- No UI for effects yet, and nothing about effects in the share link; when
  effects are added, they get a dropdown and one byte in a new payload
  version.

## First visit and dropping

- On first load with no link data, the built-in **demo path** plays (a
  smooth hand-made curve defined in `demo.c`) in Neon, with a large, softly
  pulsing "Drop an image anywhere" prompt drawn over it.
- While a file is dragged over the page (`DROP_BEGIN`/`DROP_POSITION`), the
  whole canvas shows an animated glowing border and the prompt brightens. It
  goes back on `DROP_COMPLETE` or when the drag leaves.
- On `SDL_EVENT_DROP_FILE`: decode, run the pipeline, start a fresh loop with
  the trail cleared, then delete the temp file.
- If decoding fails or the image has no usable edges, show a short toast
  ("Couldn't read that image" / "No edges found, try more Detail") and keep
  the current drawing.

## UI (cimgui C API)

A single slim, translucent bar docked at the top, plus floating panels only
when asked. Custom theme per style (rounded corners, translucent dark or
paper-colored backgrounds, accent colors matching the style), an embedded
font from `imgui/misc/fonts` (as Trebuchet embeds Roboto/Karla).

Top bar, left to right:

```
 Epicycles   Style [Neon ▾]   Circles [128 ▾] ━━●━━   Detail ━━●━━   Speed ━●━━━   ▶/❚❚   🔗 Copy link   ? How it works
```

- **Circles:** a fixed default of 128 for every image (no automatic
  per-image choice). Two controls, kept in sync: a quick dropdown of presets
  (8, 16, 32, 64, 128, 256, 512, 1024) and a slider for any count from 1 to
  1024 (logarithmic feel). Both are usable right after an image is
  generated and at any time after. Changes apply instantly (no re-tracing)
  and clear the trail; the slider applies on release, so the trail is not
  cleared constantly while dragging.
- **Detail:** greyed out while showing the demo or a shared link (no image to
  re-trace).
- **How it works:** a panel with a few short paragraphs: any closed drawing
  is a point moving around a loop; that motion can be built from circles
  spinning at whole-number speeds; the FFT finds their sizes and starting
  angles; biggest circles give the rough shape and small ones add detail; the
  image path is edges → strokes → one loop. Plain language, no formulas
  beyond one optional line.
- **Toasts:** small fading messages near the bottom ("Link copied", errors,
  long-link warning).
- Tab or H hides the whole UI for a clean view.

## Sharing

**Payload** (binary, little-endian, then base64url without padding):

| Field | Size |
|-------|------|
| format version | 1 byte (starts at 1) |
| style | 1 byte |
| circle count `N` | 2 bytes |
| largest radius | 4 bytes (float32) |
| per circle: frequency `k` | 2 bytes (int16) |
| per circle: radius | 2 bytes (quantized relative to largest radius) |
| per circle: start angle | 2 bytes (uniform over 2π) |
| pen-up range count | 1 byte (max 255) |
| per range: start, end sample index | 2 + 2 bytes |

That is about 6 bytes per circle: roughly 1 KB of link text at 128 circles
and 4 KB at 512. Only the circles currently shown are encoded. Radius
quantization is the builder's choice (linear or log); round-trip error must
be invisible at normal window sizes.

**URL:** the payload goes after `#`, e.g.
`https://qjs.github.io/epicycles/#AQAAgD...`. The fragment never leaves the
browser, so there is no server limit and GitHub Pages serves the same page.

**Copy link:** builds `origin + pathname + "#" + payload`, puts it on the
clipboard with `SDL_SetClipboardText`, updates the address bar with
`history.replaceState`, and shows "Link copied". Above about 2000 characters
the toast adds "long link: some chat apps may cut it off".

**Opening a link:** at startup read `location.hash`; if it decodes, skip the
demo and play that drawing with its style. If it does not decode, show the
demo and a toast ("That link looks broken"). About once a second the app
re-reads `location.hash` through the same call, so a link pasted into an
already-open tab also loads (builder's call: no extra JavaScript).

**Viewing a link:** the Circles dropdown offers only values up to the encoded
`N`; higher entries are shown disabled with the tooltip "the link holds N
circles". The Copy link toast mentions the count ("Link copied: 128
circles"), so the sharer knows what they are sending (builder's call).

**Pen-up ranges in links:** only the 255 longest jumps are encoded (range
count becomes 1 byte); shorter ones are drawn like normal strokes for the
recipient. This bounds jump data to about 1.4 KB of link text worst case
(builder's call).

**The only JavaScript:** two calls in `platform/web.c`, wrapped in
`#ifdef __EMSCRIPTEN__`: `emscripten_run_script_string` to read
`location.href`/`location.hash`, and `emscripten_run_script` for
`history.replaceState`. Natively, a link payload can be passed as `argv[1]`
and Copy link prints the payload to stdout and copies it.

## Build and deploy

- Submodules: `external/cimgui` (with its `imgui` submodule),
  `external/stb`, `external/Unity`, each pinned.
- cimgui: compile `cimgui.cpp`, the imgui sources, and `cimgui_impl.cpp`
  with `CIMGUI_USE_SDL3` and `CIMGUI_USE_OPENGL3` so the backends are callable
  from C; add `IMGUI_IMPL_OPENGL_ES3` under Emscripten.
- Emscripten: `--use-port=sdl3`, `-sMIN_WEBGL_VERSION=2`,
  `-sMAX_WEBGL_VERSION=2`, `-sALLOW_MEMORY_GROWTH=1`, `--shell-file
  web/shell.html`, plus `-sFORCE_FILESYSTEM=1` if SDL's drop code needs `FS`
  at runtime (verify). `-fno-exceptions -fno-rtti` and LTO for Release as in
  GravityBoost.
- `web/shell.html`: full-window canvas, dark background, same shape as
  Trebuchet's, title "Epicycles", plus a plain-text "loading" line that
  disappears when the module starts.
- `.github/workflows/pages.yml`: copy of Trebuchet's, adjusted for these
  submodules and file names; `epicycles.html` is staged as `index.html`.
- `build.sh native|web` as in GravityBoost, for convenience.

## Risks and the first spike

Three pieces are unproven in the author's projects and are checked in a
throwaway spike before anything else is built:

1. `cimgui_impl.cpp` with `CIMGUI_USE_SDL3` + `CIMGUI_USE_OPENGL3` (ES3)
   under Emscripten, driven from C.
2. SDL3's file drop in the Emscripten port (`--use-port=sdl3`), and whether
   `-sFORCE_FILESYSTEM=1` is needed.
3. `SDL_SetClipboardText` succeeding when called on the frame after a button
   click (browsers require a recent user gesture).

Fallbacks (builder's call, marked as such):
- If (1) fails: a tiny C++ backend shim in the GravityBoost style
  (`imgui_backend.cpp`, a handful of `extern "C"` functions for
  init/new-frame/render/event). All UI code stays on the cimgui C API.
- If (2) fails: the smallest `EM_JS` drop handler that writes the file into
  the in-memory filesystem; tell the author, since it adds JavaScript.
- If (3) fails: Copy link opens a small panel with the link in a selectable
  read-only text field plus "press Ctrl+C".

## Testing

Unity tests via CTest (native only), all on `epi_core`:

- Sobel/threshold on synthetic images (a filled square yields a closed
  square outline; a flat image yields no edges).
- Tracing: a square outline becomes one chain; two separate shapes give two
  chains and one pen-up jump.
- Resampling gives `S` points at equal spacing on a known curve.
- FFT: a circle path produces a single dominant coefficient at `k = 1`;
  inverse of the full set reproduces the samples.
- Share: encode → decode round trip; quantization error below a stated
  bound; garbage, truncated and wrong-version input is rejected cleanly.
- Decode: stb_image failure is reported, not crashed on.

Rendering and UI are checked by running the web build in a browser.

## Left to the builder

- Exact blur/threshold constants, minimum chain length, and the Detail
  mapping, tuned on a handful of real photos so the default looks good.
- FFT implementation (iterative radix-2 is fine at `S = 4096`).
- Trail representation (fading texture as described, or a vertex trail with
  per-vertex alpha) as long as the look matches.
- Colors, line widths, glow strength, font choice, demo curve shape.
- Radius quantization curve in the share payload.
