# Epicycles Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A WebAssembly page where a dropped image becomes line art redrawn by spinning Fourier circles, with styles, circle-count controls, a how-it-works panel and shareable `#` links.

**Architecture:** A headless C17 core library (`epi_core`: decode → edges → chains → one path → resample → FFT → circles, plus the share codec) tested with Unity, under a thin SDL3 + OpenGL ES3/WebGL2 app whose UI uses the cimgui C API. Layout, build and deploy copy `../Trebuchet`.

**Tech Stack:** C17, CMake ≥ 3.25, SDL3 (system 3.4 natively, `--use-port=sdl3` on web), OpenGL 3.3 core / WebGL2, cimgui + imgui (C API and `cimgui_impl.cpp` backends), stb_image, Unity, Emscripten (local `~/tools/emsdk`, CI `setup-emsdk` 5.0.0), GitHub Pages.

**Spec:** `docs/superpowers/specs/2026-12-20-epicycles-design.md` (read it first; this plan argues from it).

## Global Constraints

- All project code is C17. The only C++ compiled is cimgui/imgui sources (and, only if Task 1's gate fails, `src/ui/imgui_backend.cpp`).
- UI code calls the cimgui C API (`igBegin`, `igCombo`, ...), never ImGui C++.
- `epi_core` links only libm and stb_image: no SDL, no GL headers anywhere under `src/core`.
- JavaScript is limited to two calls in `src/platform/web.c`: `emscripten_run_script_string` (read `location`) and `emscripten_run_script` (`history.replaceState`). No `.js` files, no `EM_JS`, unless the user approves Task 1's drop fallback.
- Path resample count `S = 4096`. Image long side ≤ 512 px. Default circles 128; presets 8, 16, 32, 64, 128, 256, 512, 1024; slider range 1–1024.
- Styles, in this order (also the share byte): Neon = 0, Rainbow = 1, Ink = 2.
- Share payload exactly as the spec's table, format version 1, little-endian, base64url without padding, placed after `#`. At most 255 pen-up ranges (the longest ones).
- Default loop length 10 s. Long-link warning above 2000 characters.
- Warnings: `-Wall -Wextra -Wpedantic -Wconversion -Wshadow` (+ `-Wstrict-prototypes` for C) on all project targets via `epi_set_warnings`.
- Pages URL: `https://qjs.github.io/epicycles/`; web output `epicycles.html` staged as `index.html`.
- Exact user-facing copy: "Drop an image anywhere", "Tracing...", "Couldn't read that image", "No edges found, try more Detail", "That link looks broken", "Link copied: N circles", "long link: some chat apps may cut it off", tooltip "the link holds N circles".

## Review Focus

1. **Huge or odd images** (6000×4000 JPEG, 1×4000 strip, 16-bit PNG, grayscale+alpha, animated GIF): expect a downscaled, correct trace, never a crash or a multi-second freeze beyond "Tracing...". Test in Task 2.
2. **Pathological edge maps** (pure noise photo at max Detail, a full-image checkerboard): chain count and path length must be capped so ordering stays fast and memory bounded. Test in Task 4.
3. **Transparent PNG logos** (shape on alpha 0 background): edges must follow the alpha silhouette, not the invisible RGB under it. Test in Task 2.
4. **Hostile or mangled share links** (truncated, non-base64 chars, N larger than payload, pen-up end > S, version 2, empty hash, `#` with trailing `&foo`): reject cleanly, show the demo + toast, never read out of bounds. Test in Task 7.
5. **Fewer circles than requested** (link holds 40 circles, user picks preset 128; an image whose path is a single point): clamp to what exists, never index past the circle array. Test in Task 6 and Task 8.

---

## File structure

```
Epicycles/
  CMakeLists.txt  build.sh  README.md  LICENSE  .gitignore  .gitmodules
  cmake/EpiWarnings.cmake        copy of TrebWarnings.cmake, renamed epi_set_warnings / EPI_WARNINGS_AS_ERRORS
  cmake/EpiEmbed.cmake           copy of TrebEmbed.cmake, renamed epi_embed_file
  external/cimgui (+imgui)  external/stb  external/Unity
  web/shell.html
  .github/workflows/pages.yml
  src/core/types.h               shared core types (Task 2)
  src/core/image.c/.h            decode, alpha flatten, grayscale, downscale
  src/core/edges.c/.h            blur, Sobel, NMS, threshold, detail mapping
  src/core/trace.c/.h            chains, ordering, pen-up jumps, caps
  src/core/path.c/.h             normalize, resample to S, pen-up ranges
  src/core/fourier.c/.h          FFT, circles, evaluation
  src/core/drawing.c/.h          EpiDrawing lifetime, pen-down query, pipeline, demo
  src/core/share.c/.h            base64url + payload codec
  src/core/controls.c/.h         slider/preset/phase math used by the app
  src/render/gl.c/.h             GL loader (Trebuchet pattern, extended list)
  src/render/batch.c/.h          thick lines + sprite quads, additive/alpha
  src/render/bloom.c/.h          half-res separable blur + composite
  src/render/scene.c/.h          arms, circles, trail, styles, drop glow
  src/render/effects.c/.h        pen-effect hook, "None"
  src/ui/ui.c/.h  src/ui/theme.c/.h  src/ui/fonts.h
  src/platform/web.c/.h          hash, history, page URL, clipboard
  src/app.c/.h  src/main.c
  tests/CMakeLists.txt  tests/test_main.c  tests/test_<module>.c  tests/fixtures.c/.h
```

Pipeline orchestration and the demo live in `drawing.c` (not separate `demo.c`) because both just produce an `EpiDrawing`.

---

### Task 1: Repository scaffold and platform spike (go/no-go gate)

Proves the three spec risks before any feature work. The scaffold is kept; the probe code is removed in Task 10.

**Files:**
- Create: `.gitignore` (`build/`, `build-web/`, `imgui.ini`, `compile_commands.json`), `.gitmodules`, `CMakeLists.txt`, `cmake/EpiWarnings.cmake`, `cmake/EpiEmbed.cmake`, `src/main.c`, `src/app.c`, `src/app.h`, `web/shell.html`, `build.sh`
- Submodules: `external/cimgui` at `5d7cc7e12de9a868bbecc00ce2ed74e58d266f1c` (imgui at `d88f238d1d363ef387382b2e29ad12cf96f826ac`, same as Trebuchet), `external/Unity` at `b6763fbd9cedfacaa89e2ad9fd00d615a234e355`, `external/stb` (`https://github.com/nothings/stb.git`, current master commit)

**Interfaces:**
- Produces: `App *app_create(int argc, char **argv); bool app_frame(App *app); void app_destroy(App *app);` (main.c as Trebuchet's, but passing argc/argv); CMake targets `epi_imgui` (STATIC: `cimgui.cpp`, `cimgui_impl.cpp`, imgui core files, `backends/imgui_impl_sdl3.cpp`, `backends/imgui_impl_opengl3.cpp`; PUBLIC defs `CIMGUI_USE_SDL3 CIMGUI_USE_OPENGL3 IMGUI_DISABLE_OBSOLETE_FUNCTIONS=1`, plus `IMGUI_IMPL_OPENGL_ES3` on Emscripten; PUBLIC include `external/cimgui`, `.../imgui`, `.../imgui/backends`), `epi_sdl` (INTERFACE, as `treb_sdl`), executable `epicycles`.

- [ ] **Step 1:** `git init` in `~/code/Epicycles`, add the three submodules at the pins above, `git -C external/cimgui submodule update --init imgui`.
- [ ] **Step 2:** Write `CMakeLists.txt` modeled on Trebuchet's (C17/C++17, export compile commands, `epi_set_warnings`, Emscripten link flags from the spec's Build section, `-fno-exceptions -fno-rtti` on C++ targets under Emscripten, `-O3 -flto` for Release web). `epi_core` is an empty-for-now STATIC lib added in Task 2. Shell file `web/shell.html`: Trebuchet's shell, title "Epicycles", background `#0b0b10`, plus `<div id="loading">Loading…</div>` hidden by `Module.onRuntimeInitialized`. (This shell script block is not counted as project JavaScript; it is the Emscripten template.)
- [ ] **Step 3:** `app.c` probe: SDL window (resizable, high-pixel-density), GL context (ES 3.0 on web, 3.3 core natively; `gl_load` arrives in Task 9, so call only GL 1.1 `glClear`/`glViewport` here), cimgui context, `ImGui_ImplSDL3_InitForOpenGL` + `ImGui_ImplOpenGL3_Init("#version 300 es"` on web / `"#version 330 core"` natively`)`. Each frame: clear, `igShowDemoWindow`, one window with a "Copy test" button that sets a flag, and on the next frame calls `SDL_SetClipboardText("epicycles clipboard probe")`. Log every `SDL_EVENT_DROP_BEGIN/POSITION/FILE/COMPLETE` with `SDL_Log`, and for `DROP_FILE` log the path and the file size read through `SDL_LoadFile`.
- [ ] **Step 4:** Native build: `./build.sh native && ./build/epicycles`. Expected: demo window renders; dropping a PNG from the file manager logs its path and byte size; pasting after "Copy test" gives the probe text.
- [ ] **Step 5:** Web build: `source ~/tools/emsdk/emsdk_env.sh && ./build.sh web && python3 -m http.server -d build-web 8080`, open `http://localhost:8080/epicycles.html` in the built-in browser. Expected: demo window renders, console shows the drop log with a `/tmp/filedrop/0/<name>` path and the right byte size, clipboard holds the probe text after clicking.
- [ ] **Step 6: Gate.** Record results in `docs/spike-notes.md` (one paragraph per risk: worked / fallback used / flags needed).
  - cimgui backends fail to compile or link from C → add `src/ui/imgui_backend.cpp` with `extern "C"` `epi_imgui_init(SDL_Window*, void *gl_ctx, const char *glsl)`, `epi_imgui_process_event(const SDL_Event*)`, `epi_imgui_new_frame(void)`, `epi_imgui_render(void)`, `epi_imgui_shutdown(void)` (GravityBoost `imgui_sdl3.cpp` pattern), drop `cimgui_impl.cpp`, continue.
  - Drop file missing on web → first try `-sFORCE_FILESYSTEM=1`. If still missing, **stop and ask the user** before adding any `EM_JS`.
  - Clipboard fails on web → note it; Task 11 uses the selectable-text-field fallback.
- [ ] **Step 7:** Commit: `git add -A && git commit -m "chore: scaffold SDL3 + cimgui + WebGL2 app and platform spike"`.

---

### Task 2: Core types, test harness, image decode

**Files:**
- Create: `src/core/types.h`, `src/core/image.h`, `src/core/image.c`, `src/core/stb_image_impl.c`, `tests/CMakeLists.txt`, `tests/test_main.c`, `tests/fixtures.h`, `tests/fixtures.c`, `tests/test_image.c`
- Modify: `CMakeLists.txt` (add `epi_core`, CTest + Unity when not Emscripten, as Trebuchet)

**Interfaces:**
- Produces, in `types.h`:
  ```c
  typedef struct { float x, y; } EpiVec2;
  typedef enum { EPI_STYLE_NEON = 0, EPI_STYLE_RAINBOW = 1, EPI_STYLE_INK = 2, EPI_STYLE_COUNT } EpiStyle;
  typedef struct { int w, h; float *px; } EpiGray;            /* row-major, 0 = black .. 1 = white */
  typedef enum { EPI_OK = 0, EPI_ERR_DECODE, EPI_ERR_NO_EDGES, EPI_ERR_MEMORY } EpiStatus;
  #define EPI_MAX_IMAGE_SIDE 512
  #define EPI_SAMPLES 4096
  ```
- Produces, in `image.h`:
  `EpiStatus epi_image_from_memory(const unsigned char *bytes, size_t len, int max_side, EpiGray *out);`
  `EpiStatus epi_image_load_file(const char *path, int max_side, EpiGray *out);` (reads with stdio, then from_memory)
  `void epi_gray_free(EpiGray *g);`
- Produces, in `tests/fixtures.h` (test-only helpers used by later tasks):
  `EpiGray fx_gray_filled_rect(int w, int h, int x0, int y0, int x1, int y1);` (white bg, black rect)
  `unsigned char *fx_png_rgba(int w, int h, const unsigned char *rgba, int *out_len);` (uses `stb_image_write.h` from `external/stb`, test-only)

- [ ] **Step 1: Write failing tests** in `tests/test_image.c`:
  ```c
  void test_image_rejects_garbage(void)        /* "not an image" bytes -> EPI_ERR_DECODE, out.px == NULL */
  void test_image_decodes_png_to_gray(void)    /* 4x4 red PNG -> w==4,h==4, every px within 0.01 of luma(255,0,0)/255 = 0.299 (Rec.601) */
  void test_image_downscales_long_side(void)   /* 2000x500 PNG -> w==512, h==128 */
  void test_image_keeps_small_images(void)     /* 300x200 -> 300x200 */
  void test_image_extreme_aspect(void)         /* 4000x1 -> 512x1 (h never below 1) */
  void test_image_alpha_becomes_silhouette(void)/* 8x8 RGBA: RGB all black, alpha 255 in centre 4x4 else 0 -> centre px < 0.1, border px > 0.9 */
  ```
  Register them in `test_main.c` (Trebuchet style: declarations + `RUN_TEST`).
- [ ] **Step 2:** `cmake -B build && cmake --build build && ctest --test-dir build --output-on-failure` → FAIL (undefined `epi_image_from_memory`).
- [ ] **Step 3: Implement** `image.c`. Decode with `stbi_load_from_memory(..., 4)`; composite onto white using alpha (`c = a*rgb + (1-a)*1`) so transparent logos become dark shapes on white; luma Rec.601; downscale with box filter (area average) to fit `max_side`, rounding dimensions and clamping to ≥ 1. `stb_image_impl.c` holds `#define STB_IMAGE_IMPLEMENTATION` with `STBI_NO_STDIO` off, `STBI_ONLY_PNG STBI_ONLY_JPEG STBI_ONLY_GIF STBI_ONLY_BMP STBI_ONLY_TGA`. Compile stb with warnings off (SYSTEM include).
- [ ] **Step 4:** Run ctest → PASS.
- [ ] **Step 5:** Commit `feat(core): image decode to downscaled grayscale`.

---

### Task 3: Edge detection

**Files:** Create `src/core/edges.h`, `src/core/edges.c`, `tests/test_edges.c`

**Interfaces:**
- Consumes: `EpiGray` (Task 2).
- Produces:
  `typedef struct { int w, h; unsigned char *on; } EpiEdgeMap;` (1 = edge pixel)
  `EpiStatus epi_edges_detect(const EpiGray *g, float detail, EpiEdgeMap *out);` `detail` in [0, 1], higher keeps more edges; returns `EPI_ERR_NO_EDGES` (with a valid, all-zero map) when nothing survives.
  `void epi_edges_free(EpiEdgeMap *e);`
  `float epi_detail_threshold(float detail);` (monotonically decreasing in detail)
  `int epi_detail_min_chain(float detail);` (monotonically non-increasing, ≥ 2)
  `#define EPI_DETAIL_DEFAULT 0.5f`

- [ ] **Step 1: Failing tests:**
  ```c
  void test_edges_flat_image_has_none(void)        /* 64x64 all 0.5 -> EPI_ERR_NO_EDGES, sum(on)==0 */
  void test_edges_square_outline(void)             /* 64x64, rect 16..47 -> every on-pixel within 2 px of the rect border; >= 100 on-pixels; none deeper than 3 px inside */
  void test_edges_are_thin(void)                   /* same image: no 2x2 block fully on (NMS works) */
  void test_edges_more_detail_more_edges(void)     /* fixture noise+rect image: count(detail 0.9) >= count(detail 0.1) */
  void test_detail_mappings_monotonic(void)        /* threshold(0) > threshold(1); min_chain(0) >= min_chain(1) >= 2 */
  ```
- [ ] **Step 2:** Run → FAIL.
- [ ] **Step 3: Implement.** 5×5 Gaussian (σ≈1.2), Sobel magnitude + direction quantized to 4 bins, non-max suppression, single threshold from `epi_detail_threshold` relative to the image's max magnitude (so contrast doesn't matter), border pixels cleared. Constants are the builder's to tune in Task 12.
- [ ] **Step 4:** Run → PASS. **Step 5:** Commit `feat(core): Sobel edge detection with detail control`.

---

### Task 4: Chains and ordering

**Files:** Create `src/core/trace.h`, `src/core/trace.c`, `tests/test_trace.c`

**Interfaces:**
- Consumes: `EpiEdgeMap` (Task 3).
- Produces:
  ```c
  typedef struct { EpiVec2 *pts; int count; } EpiChain;          /* pixel coordinates */
  typedef struct { EpiVec2 *pts; int count; unsigned char *pen_down; } EpiPolyline;
  /* pen_down[i] != 0 means segment pts[i] -> pts[i+1] is a stroke; count-1 entries */
  #define EPI_MAX_CHAINS 4000
  #define EPI_MAX_PATH_POINTS 200000
  int  epi_trace_chains(const EpiEdgeMap *e, int min_len, EpiChain **out);  /* returns count, -1 on OOM */
  EpiStatus epi_trace_order(EpiChain *chains, int n, EpiPolyline *out);    /* EPI_ERR_NO_EDGES if n == 0 */
  void epi_chains_free(EpiChain *c, int n);
  void epi_polyline_free(EpiPolyline *p);
  ```

- [ ] **Step 1: Failing tests:**
  ```c
  void test_trace_square_is_one_chain(void)        /* edge map: 1-px square outline 20x20 -> 1 chain, count >= 76 */
  void test_trace_drops_short_chains(void)         /* square + 3 isolated pixels, min_len 5 -> 1 chain */
  void test_trace_two_shapes_one_jump(void)        /* two separate squares -> 2 chains; ordered polyline has exactly 1 segment with pen_down==0 */
  void test_order_starts_with_longest(void)        /* small square + big square -> pts[0] belongs to big square */
  void test_order_flips_chain_for_nearest_end(void)/* two horizontal lines A (0..10,0) and B (30..12, 0) -> after A ends at x=10 the next point is x=12 */
  void test_trace_caps_noise(void)                 /* 256x256 checkerboard of single on-pixels, min_len 2 -> chains <= EPI_MAX_CHAINS, polyline count <= EPI_MAX_PATH_POINTS, returns within the test (no hang) */
  ```
- [ ] **Step 2:** Run → FAIL.
- [ ] **Step 3: Implement.** Tracing: scan for unvisited on-pixels; prefer starting at endpoints (pixels with exactly one 8-neighbour) so open curves are walked once end to end; greedy walk preferring 4-neighbours then diagonals. When over `EPI_MAX_CHAINS`, keep the longest. Ordering (spec step 5): start with the longest chain, then repeatedly take the nearest unused chain end (either end, reverse when needed). O(n²) is fine at the cap. Jump segments get `pen_down = 0`. Truncate at `EPI_MAX_PATH_POINTS` by dropping the shortest chains first.
- [ ] **Step 4:** Run → PASS. **Step 5:** Commit `feat(core): trace edge chains into one ordered path`.

---

### Task 5: Normalize and resample

**Files:** Create `src/core/path.h`, `src/core/path.c`, `tests/test_path.c`

**Interfaces:**
- Consumes: `EpiPolyline` (Task 4).
- Produces:
  ```c
  typedef struct { unsigned short start, end; } EpiPenUp;   /* sample indices, end exclusive, end <= EPI_SAMPLES */
  void epi_path_normalize(EpiPolyline *p);   /* bbox centre -> (0,0), longest bbox side -> 2 (fits [-1,1]); image y-down becomes y-up */
  EpiStatus epi_path_resample(const EpiPolyline *p, int S, EpiVec2 *out, EpiPenUp **penups, int *penup_count);
  ```
  Resample treats the polyline as closed (last → first is a pen-up segment), places `S` samples at equal arc length, and reports a range for every maximal run of samples lying on pen-up segments. Zero total length → `EPI_ERR_NO_EDGES`.

- [ ] **Step 1: Failing tests:**
  ```c
  void test_normalize_fits_unit_box(void)       /* rect (10,10)-(110,60) -> x in [-1,1], y in [-0.5,0.5] within 1e-5; y flipped */
  void test_resample_equal_spacing(void)        /* closed square polyline -> 4096 samples, |p[i+1]-p[i]| within 1% of perimeter/4096 */
  void test_resample_circle_on_circle(void)     /* 360-pt circle r=1 -> every sample within 1e-3 of radius 1 */
  void test_resample_reports_jump_range(void)   /* two strokes + jump -> penup_count == 2 (middle jump + closing), each range non-empty, ranges sorted, end <= 4096 */
  void test_resample_single_point_fails(void)   /* 1 point -> EPI_ERR_NO_EDGES */
  ```
- [ ] **Step 2:** FAIL. **Step 3:** Implement. **Step 4:** PASS. **Step 5:** Commit `feat(core): normalize and resample path`.

---

### Task 6: Fourier circles

**Files:** Create `src/core/fourier.h`, `src/core/fourier.c`, `tests/test_fourier.c`

**Interfaces:**
- Consumes: samples from Task 5.
- Produces:
  ```c
  typedef struct { short k; float radius; float phase; } EpiCircle;
  void epi_fft(float *re, float *im, int n, bool inverse);                 /* n power of two, in place, inverse scales by 1/n */
  EpiStatus epi_fourier_circles(const EpiVec2 *samples, int S, EpiCircle *out);   /* out has S entries, sorted radius desc, ties by |k| asc */
  EpiVec2 epi_fourier_eval(const EpiCircle *c, int n, float t, EpiVec2 *centers); /* centers: n+1 entries or NULL; returns pen */
  ```
  Convention: `c_k = (1/S) Σ_j z_j e^{-2πi k j / S}`, `z(t) = Σ r_k e^{i(2π k t + φ_k)}`, so `z(j/S) = z_j` with all `S` circles. `k` in `[-S/2, S/2-1]`. `centers[0] = (0,0)`, `centers[i+1] = centers[i] + arm i`. Callers pass `n = min(requested, available)`; `epi_fourier_eval` itself also treats `n < 0` as 0.

- [ ] **Step 1: Failing tests:**
  ```c
  void test_fft_roundtrip(void)                 /* random 64-pt signal -> fft -> inverse -> within 1e-5 */
  void test_circle_path_is_one_circle(void)     /* z_j = 0.8 e^{2πij/S} -> out[0].k==1, radius 0.8±1e-4, out[1].radius < 1e-4 */
  void test_offset_is_k0(void)                  /* z_j = 0.3 + 0.5 e^{2πij/S} -> circles with k=1 (0.5) and k=0 (0.3) top two */
  void test_all_circles_reproduce_samples(void) /* square samples: eval(all S, j/S) within 1e-3 of sample j for j in 0..S step 97 */
  void test_sorted_descending(void)
  void test_eval_zero_circles_is_origin(void)   /* n = 0 and n = -3 -> (0,0), centers[0] = (0,0) */
  ```
- [ ] **Step 2:** FAIL. **Step 3:** Iterative radix-2 FFT (spec allows); `qsort` by radius. **Step 4:** PASS. **Step 5:** Commit `feat(core): FFT epicycle circles`.

---

### Task 7: Share codec

**Files:** Create `src/core/share.h`, `src/core/share.c`, `tests/test_share.c`

**Interfaces:**
- Consumes: `EpiCircle`, `EpiPenUp`, `EpiStyle`.
- Produces:
  ```c
  typedef struct {
      EpiStyle style;
      EpiCircle *circles; int circle_count;      /* sorted desc */
      EpiPenUp *penups;   int penup_count;
  } EpiShare;
  size_t epi_base64url_encode(const unsigned char *in, size_t n, char *out, size_t cap);   /* returns chars written (no NUL counted), 0 if cap too small */
  long   epi_base64url_decode(const char *in, size_t n, unsigned char *out, size_t cap);   /* -1 on invalid char/length */
  size_t epi_share_encode(EpiStyle style, const EpiCircle *c, int n,
                          const EpiPenUp *p, int np, char *out, size_t cap);   /* keeps the 255 longest ranges; returns length, 0 on failure; out NUL-terminated */
  bool   epi_share_decode(const char *text, EpiShare *out);                    /* stops at first char not in the base64url alphabet ('&', '?', end) */
  void   epi_share_free(EpiShare *s);
  ```
  Payload layout and sizes exactly as the spec's table. Radius quantization: linear `q = round(65535 * r / r_max)` (builder's call per spec; keep it unless the bound fails). Angle: `q = round(65536 * wrap(φ, [0,2π)) / 2π) mod 65536`. Kept pen-up ranges are re-sorted by `start` after picking the longest.

- [ ] **Step 1: Failing tests:**
  ```c
  void test_base64url_known_vectors(void)        /* "" -> "", "f" -> "Zg", "foob" -> "Zm9vYg", 0xFB 0xFF -> "-_8" */
  void test_share_roundtrip_exact_fields(void)   /* style, n, k values identical; penups identical */
  void test_share_error_bound(void)              /* square path, 512 circles: max |eval(orig,t) - eval(decoded,t)| over 256 t < 0.003 */
  void test_share_keeps_255_longest_penups(void) /* 300 ranges of distinct length -> 255 decoded, all >= the 46th shortest, sorted by start */
  void test_share_size(void)                     /* 128 circles, 0 penups -> strlen <= 1040 */
  void test_share_rejects_garbage(void)          /* "", "!!!!", "AQ" (truncated), version byte 2, style 7, N claims 500 but 10 present, penup end 5000 -> false, out zeroed */
  void test_share_ignores_trailing_params(void)  /* valid payload + "&utm=x" decodes */
  ```
- [ ] **Step 2:** FAIL. **Step 3:** Implement with explicit little-endian byte packing (no struct casts). **Step 4:** PASS. **Step 5:** Commit `feat(core): share link codec`.

---

### Task 8: Drawing, pipeline, demo, controls math

**Files:** Create `src/core/drawing.h`, `src/core/drawing.c`, `src/core/controls.h`, `src/core/controls.c`, `tests/test_drawing.c`, `tests/test_controls.c`

**Interfaces:**
- Consumes: Tasks 2–7.
- Produces:
  ```c
  typedef struct {
      EpiCircle *circles; int circle_count;   /* sorted desc; S for images, fewer for links */
      EpiPenUp  *penups;  int penup_count;
      bool from_image;                        /* false for demo/link: Detail disabled */
  } EpiDrawing;
  EpiStatus epi_pipeline_run(const EpiGray *g, float detail, EpiDrawing *out);   /* spec steps 2-8 */
  void epi_drawing_demo(EpiDrawing *out);                     /* smooth closed hand-made curve, no penups */
  bool epi_drawing_from_share(const EpiShare *s, EpiDrawing *out);  /* moves arrays, from_image = false */
  bool epi_drawing_pen_down(const EpiDrawing *d, float t);    /* t in [0,1) -> sample floor(t*S) not in any penup */
  void epi_drawing_free(EpiDrawing *d);

  /* controls.h */
  extern const int EPI_CIRCLE_PRESETS[8];                   /* 8,16,32,64,128,256,512,1024 */
  #define EPI_CIRCLES_DEFAULT 128
  int   epi_circles_from_slider(float u);                   /* u in [0,1] -> round(2^(10u)), clamp 1..1024 */
  float epi_slider_from_circles(int n);                     /* inverse, log2(n)/10 */
  int   epi_circles_clamp(int requested, int available);    /* min(requested, available), >= 0 */
  float epi_phase_advance(float t, float dt, float loop_seconds, float speed);  /* wraps to [0,1) */
  ```

- [ ] **Step 1: Failing tests:**
  ```c
  void test_pipeline_square_image(void)        /* fixture filled rect 128x128 -> EPI_OK, circle_count == 4096, eval(all, t) bbox within 5% of [-1,1]^2 */
  void test_pipeline_flat_image_no_edges(void) /* EPI_ERR_NO_EDGES, out zeroed */
  void test_demo_is_closed_and_nonempty(void)  /* circle_count >= 64, eval(t=0) ≈ eval(t=1) */
  void test_pen_down_respects_ranges(void)     /* penup {100,200}: t=150/4096 -> false, t=50/4096 -> true */
  void test_circles_slider_roundtrip(void)     /* slider(0)=1, slider(1)=1024, from_slider(slider_from(128)) == 128 */
  void test_circles_clamp(void)                /* (128, 40) -> 40; (8, 4096) -> 8; (5, 0) -> 0 */
  void test_phase_wraps(void)                  /* (0.95, 1.0, 10, 1) -> 0.05 ±1e-6; speed 0 -> unchanged */
  ```
- [ ] **Step 2:** FAIL. **Step 3:** Implement; `epi_pipeline_run` owns all temporaries and frees them on every path. **Step 4:** PASS. **Step 5:** Commit `feat(core): pipeline, demo drawing and control math`.

---

### Task 9: Renderer (scene, trail, glow, styles, effect hook)

No unit tests (spec: rendering checked in the browser). Verify by a temporary hook in `app.c` that plays the demo drawing.

**Files:** Create `src/render/gl.h/.c` (Trebuchet loader; add to `EPI_GL_FUNCS`: framebuffer, renderbuffer-free texture, `glUniform1f/2f/1i`, `glActiveTexture`, `glBlendFuncSeparate`, `glDrawArraysInstanced` only if used), `src/render/batch.h/.c`, `src/render/bloom.h/.c`, `src/render/effects.h/.c`, `src/render/scene.h/.c`. Modify `CMakeLists.txt`, `src/app.c`.

**Interfaces:**
- Consumes: `EpiDrawing`, `epi_fourier_eval`, `epi_drawing_pen_down`, `EpiStyle`.
- Produces:
  ```c
  /* batch.h: thick lines and sprites, drawn as quads (WebGL ignores glLineWidth) */
  typedef struct SpriteBatch SpriteBatch;
  typedef enum { EPI_BLEND_ALPHA, EPI_BLEND_ADD } EpiBlend;
  SpriteBatch *batch_create(void);  void batch_destroy(SpriteBatch *b);
  void batch_begin(SpriteBatch *b, const float view[4], EpiBlend blend);   /* view: scale x,y, offset x,y: clip = p*scale + offset */
  void batch_line(SpriteBatch *b, EpiVec2 a, EpiVec2 c, float width_px, const float rgba[4]);
  void batch_ring(SpriteBatch *b, EpiVec2 centre, float radius, float width_px, const float rgba[4]);
  void batch_sprite(SpriteBatch *b, EpiVec2 p, float size_px, const float rgba[4]); /* soft round dot */
  void batch_end(SpriteBatch *b);

  /* effects.h: exactly the spec's PenState and PenEffect, plus */
  typedef struct EffectDrawContext { float view[4]; EpiStyle style; SpriteBatch *sprites; } EffectDrawContext;
  int effects_count(void);  const PenEffect *effects_get(int i);   /* index 0 = "None" */

  /* scene.h */
  typedef struct Scene Scene;
  Scene *scene_create(void);  void scene_destroy(Scene *s);
  void scene_resize(Scene *s, int w_px, int h_px);
  void scene_set_drawing(Scene *s, const EpiDrawing *d);    /* borrows d; resets t, clears trail, effect reset */
  void scene_set_circles(Scene *s, int n);                   /* clamped via epi_circles_clamp; clears trail */
  void scene_set_style(Scene *s, EpiStyle st);
  void scene_set_drop_glow(Scene *s, float amount);          /* 0..1 animated border */
  void scene_update(Scene *s, float dt, float speed, bool playing);   /* loop 10 s at speed 1 */
  void scene_render(Scene *s);
  ```
- [ ] **Step 1:** GL loader + `batch.c`; temporary app hook draws one ring and line. Run native; expected visible shapes.
- [ ] **Step 2:** `scene.c` arms/circles from `epi_fourier_eval` (centers buffer), view fits [-1,1]² with 8% margin preserving aspect, HiDPI via pixel size. Run with demo drawing; expected spinning chain.
- [ ] **Step 3:** Trail into a persistent RGBA8 texture: each frame draw a fullscreen fade (multiply toward transparent) tuned so a stroke keeps ≥ 30% brightness after one loop, then the new pen segment(s) (sub-step pen eval so fast pens draw smooth curves); pen-up segments at 10% alpha (Neon/Rainbow) or skipped (Ink). Expected: full demo visible near loop end, earlier loop fading.
- [ ] **Step 4:** `bloom.c`: bright layer (trail + arms + pen + effects + drop border) → half-res, 9-tap separable Gaussian H then V, additive composite. Skipped for Ink.
- [ ] **Step 5:** Styles per spec (Neon cyan→magenta by t, white-hot pen, faint violet rings; Rainbow `hsv(t,0.85,1)`; Ink near-black on `#f4f1ea`, pale gray rings). `effects.c` with "None"; scene calls `update` each frame with `PenState` and `draw` inside the bright layer; `reset` wherever trail clears.
- [ ] **Step 6:** Web build check in the built-in browser for all three styles (temporary key 1/2/3). Expected: glow visible in Neon/Rainbow, none in Ink; no GL errors in console.
- [ ] **Step 7:** Commit `feat(render): epicycle scene with glowing trail, styles and pen-effect hook`.

---

### Task 10: App state, UI and dropping

**Files:** Create `src/ui/ui.h/.c`, `src/ui/theme.h/.c`, `src/ui/fonts.h`. Modify `src/app.c` (remove Task 1 probes and Task 9 hooks), `CMakeLists.txt` (embed `Karla-Regular.ttf` as `epi_font_body` and `Roboto-Medium.ttf` as `epi_font_title` via `epi_embed_file`).

**Interfaces:**
- Consumes: Scene API (Task 9), core (Tasks 2–8).
- Produces:
  ```c
  typedef struct UiState {
      EpiStyle style; int circles; int circles_max; float detail; bool detail_enabled;
      float speed; bool playing; bool show_ui; bool show_help; bool busy; float drop_hover;
      bool show_prompt;                         /* true while the demo is showing */
  } UiState;
  typedef struct UiActions { bool style_changed, circles_changed, detail_released, copy_link; } UiActions;
  bool ui_init(SDL_Window *w, SDL_GLContext ctx);   void ui_shutdown(void);
  bool ui_process_event(const SDL_Event *e);        /* true if ImGui wants it */
  UiActions ui_frame(UiState *st);                  /* builds the bar, panels, prompt, toasts */
  void ui_render(void);
  void ui_toast(const char *msg);                   /* fades after ~3 s */
  void theme_apply(EpiStyle st);                    /* igGetStyle() colours, rounding, alpha */
  ```
- [ ] **Step 1:** Top bar per spec layout (no window decoration, translucent, full width, auto height). Circles preset combo + log slider in sync through `epi_circles_from_slider`/`epi_slider_from_circles`; slider applies on `igIsItemDeactivatedAfterEdit`; entries above `circles_max` disabled with tooltip "the link holds N circles". Detail slider disabled when `!detail_enabled`, applies on release. Speed slider 0.25–4×, play/pause button. Fonts loaded with `FontDataOwnedByAtlas = false`.
- [ ] **Step 2:** "How it works" panel with the spec's five points in plain language (copy is the builder's, max ~150 words, one optional formula line `z(t) = Σ r·e^{i(2πkt+φ)}`). Toasts bottom-centre. Prompt "Drop an image anywhere" in the title font, centred, pulsing alpha, brighter while `drop_hover > 0`. Tab or H toggles `show_ui`; Space toggles play (when ImGui does not want keyboard).
- [ ] **Step 3:** `theme.c`: one palette per style, rounded 8 px, window alpha ~0.75 dark (Neon/Rainbow) or paper (Ink), accent colours matching the scene.
- [ ] **Step 4:** App state machine in `app.c`: startup → demo (Task 11 adds link check); `DROP_BEGIN/POSITION` → `drop_hover` eases to 1, `DROP_COMPLETE` → eases to 0; `DROP_FILE` → set `busy`, render one frame showing "Tracing...", then `epi_image_load_file` + `epi_pipeline_run` with current detail; on success keep the `EpiGray` for re-trace, swap the drawing, `from_image = true`, `circles = 128`; on `EPI_ERR_DECODE` toast "Couldn't read that image", on `EPI_ERR_NO_EDGES` toast "No edges found, try more Detail", keep old drawing either way; `SDL_RemovePath` the temp file. Detail release re-runs the pipeline on the kept image.
- [ ] **Step 5:** Manual check native and web: drop a PNG logo, a JPEG photo, a text file, a 6000×4000 JPEG (Review Focus 1: must finish and show "Tracing..." first), a transparent PNG (Review Focus 3). Change circles via preset and slider, styles, Detail, speed, hide UI.
- [ ] **Step 6:** Commit `feat(app): cimgui top bar, themes, how-it-works, drop to draw`.

---

### Task 11: Share links

**Files:** Create `src/platform/web.h/.c`. Modify `src/app.c`, `src/main.c` (native argv payload).

**Interfaces:**
- Consumes: `epi_share_encode/decode`, `epi_drawing_from_share`, `ui_toast`.
- Produces:
  ```c
  void web_init(int argc, char **argv);                 /* native: argv[1] is the payload */
  bool web_read_hash(char *buf, size_t cap);           /* without '#'; false if empty */
  bool web_page_base(char *buf, size_t cap);           /* origin + pathname; native: "epicycles:" */
  void web_set_hash(const char *payload);              /* history.replaceState(null, '', '#' + payload) */
  bool web_copy_text(const char *text);                /* SDL_SetClipboardText; native also prints to stdout */
  ```
- [ ] **Step 1:** Implement `web.c` with only the two allowed script calls (escape nothing user-controlled into the script: the payload alphabet is base64url only, assert it before building the `replaceState` string).
- [ ] **Step 2:** Startup: if `web_read_hash` decodes → drawing from share, its style, `circles = circles_max = circle_count`, Detail disabled, no prompt; if it is non-empty but fails → demo + toast "That link looks broken". Poll the hash once per second; on change, same handling.
- [ ] **Step 3:** Copy link: encode current circles (`epi_circles_clamp(circles, count)`), style, pen-ups; build `base + "#" + payload`; `web_copy_text`, `web_set_hash` (and remember it so polling doesn't reload), toast "Link copied: N circles", appending " — long link: some chat apps may cut it off" above 2000 chars. If Task 1 recorded a clipboard failure, instead open a small window with the URL in `igInputText` (`ImGuiInputTextFlags_ReadOnly | AutoSelectAll`) and "press Ctrl+C".
- [ ] **Step 4:** Browser check: copy a link from a photo, open it in a new tab → same drawing and style, Detail greyed, presets above N disabled. Paste a different link into the open tab's address bar → loads within ~1 s. Edit the hash to `#AQ` → demo + "That link looks broken" (Review Focus 4).
- [ ] **Step 5:** Commit `feat(share): copy and open drawing links`.

---

### Task 12: Tuning, deploy and docs

**Files:** Create `.github/workflows/pages.yml`, `README.md`, `LICENSE` (MIT, same holder line as Trebuchet's). Modify tuning constants in `src/core/edges.c`, `src/core/trace.c`, `src/render/scene.c`. Delete `docs/spike-notes.md` content into README "Notes" if still relevant.

- [ ] **Step 1:** Tune on at least five real images (portrait photo, landscape photo, logo with transparency, line drawing, text screenshot) at Detail 0.5 and 128 circles: each must be recognizable (anti-goal: no unreadable scribble). Adjust `epi_detail_threshold`, `epi_detail_min_chain`, blur σ. Keep core tests passing (`ctest --test-dir build --output-on-failure`).
- [ ] **Step 2:** `pages.yml`: Trebuchet's workflow with submodule step `git submodule update --init --depth 1 external/cimgui external/stb` + `git -C external/cimgui submodule update --init --depth 1 imgui`, emsdk 5.0.0, stage `epicycles.js`, `epicycles.wasm`, `epicycles.html` → `index.html` (plus `epicycles.data` only if the build emits one).
- [ ] **Step 3:** README: what it is, live URL, setup (submodule commands), native and web build commands (as Trebuchet's README), controls (drop, Tab/H, Space), how sharing works.
- [ ] **Step 4:** Full check: `cmake --build build && ctest --test-dir build --output-on-failure` all PASS; web Release build served locally works end to end in the built-in browser.
- [ ] **Step 5:** Commit `chore: tune defaults, Pages deploy, README`.
- [ ] **Step 6:** Hand off to the user (do not do these yourself): create the GitHub repo `Qjs/epicycles`, add it as `origin`, push `main`, and set Settings → Pages → Source to "GitHub Actions".
