# Epicycles

Drop an image onto the page and watch a chain of spinning circles draw it.

**Live:** https://qjs.github.io/epicycles/

Any closed drawing can be traced by one point travelling once around a loop, and that motion
can be built by chaining circles tip to tail, each spinning a whole number of times per loop.
Epicycles finds the outlines in your image (Sobel edge detection), joins them into one stroke,
takes a Fourier transform of 4096 points along it, and animates the circles.

- **Load an image** (PNG, JPEG, GIF or BMP). It is decoded in the browser and never uploaded. Four ways in:
  - Drop a file anywhere on the page.
  - Click **Open image** to choose one.
  - Right-click an image on any website, choose **Copy image**, then press **Ctrl+V** (Cmd+V on a Mac).
  - Drag an image in from another tab. This works when the site allows it; when it doesn't, copy and paste instead.
- **Draw:** press **Draw** (or `D`), sketch one line with the mouse or a finger, and let go. The circles redraw it.
  A line that ends near where it started comes out closed.
- **Circles:** pick a preset (8 to 1024) or drag the slider; fewer circles draw a smoother, simpler shape.
- **Detail:** how many outlines are kept from the image.
- **Styles:** Neon, Rainbow and Ink.
- **Copy link:** the circles themselves are encoded after the `#` in the URL, so anyone who
  opens the link sees the same drawing. No server is involved.
- **Keys:** Space plays or pauses; D starts a drawing (Escape cancels); Tab or H hides the interface.

## Building

Needs CMake 3.25+, a C17 compiler and git submodules (`git submodule update --init --recursive`).

Native (SDL3 from the system):

```bash
./build.sh native
./build/epicycles            # optional: pass a share link or payload as the first argument
```

Web (Emscripten 5.0.0):

```bash
./build.sh web
cd build-web && python3 -m http.server 8080   # open http://localhost:8080/epicycles.html
```

Tests (core library, Unity):

```bash
ctest --test-dir build --output-on-failure
```

## Layout

- `src/core/`: headless C: image decode (stb_image), edges, tracing, resampling, FFT, share links.
- `src/render/`: WebGL2/GLES3 sprite batch, bloom, pen effects registry.
- `src/ui/`: cimgui top bar, themes, help panel.
- `src/platform/web.c`: the URL hash and clipboard, through a few one-line `emscripten_run_script` calls.
- `web/shell.html`: the page. Its only script is two small listeners (the file picker and image paste),
  which SDL's web port can't do; they hand the image to C. Everything else is C.

Built with SDL3, cimgui (Dear ImGui), stb_image and Unity. MIT licensed.
