# Epicycles

Drop an image onto the page and watch a chain of spinning circles draw it.

**Live:** https://qjs.github.io/epicycles/

Any closed drawing can be traced by one point travelling once around a loop, and that motion
can be built by chaining circles tip to tail, each spinning a whole number of times per loop.
Epicycles finds the outlines in your image (Sobel edge detection), joins them into one stroke,
takes a Fourier transform of 4096 points along it, and animates the circles.

- **Drop any image:** PNG, JPEG, GIF or BMP. It is decoded in the browser and never uploaded.
- **Circles:** pick a preset (8 to 1024) or drag the slider; fewer circles draw a smoother, simpler shape.
- **Detail:** how many outlines are kept from the image.
- **Styles:** Neon, Rainbow and Ink.
- **Copy link:** the circles themselves are encoded after the `#` in the URL, so anyone who
  opens the link sees the same drawing. No server is involved.
- **Keys:** Space plays or pauses; Tab or H hides the interface.

## Building

Needs CMake 3.20+, a C17 compiler and git submodules (`git submodule update --init --recursive`).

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
- `src/platform/web.c`: the only JavaScript (two one-line `emscripten_run_script` calls for the URL hash).

Built with SDL3, cimgui (Dear ImGui), stb_image and Unity. MIT licensed.
