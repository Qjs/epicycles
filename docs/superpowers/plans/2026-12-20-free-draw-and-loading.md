# Free Draw and More Ways to Load an Image: Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add one-stroke free draw, an Open image button, image paste, and dragging an image in from another browser tab.

**Architecture:**
- The stroke becomes circles in a new headless core function, `epi_drawing_from_stroke`, which reuses normalize, resample and FFT.
- The app gains a draw mode that records pointer input and shows it live through the scene.
- All new image sources feed the existing job queue, either as a file path or as an in-memory byte buffer.
- Web-only listeners live in `web/shell.html` and call one exported C function.

**Tech Stack:** C17, SDL3 (3.2.30 web port / system 3.4 native), cimgui, stb_image, Emscripten 5.0.0 (`emscripten_fetch`), Unity.

**Spec:** `docs/superpowers/specs/2026-12-20-free-draw-and-loading-design.md` (builds on `2026-12-20-epicycles-design.md`)

## Global Constraints

- One stroke only; release starts the circles at the current circle count (default 128). Detail is disabled for drawings.
- A stroke is rejected below **40 px** total length or **8 points**, with the toast "Draw a longer line". Points closer than **2 px** to the last kept point are skipped.
- The closing segment is drawn only when the end is within **5%** of the drawing's size (its longest bounding-box side) of the start. Otherwise the return leg is a pen-up.
- Copy exactly:
  - Hint: "Draw one line. The circles start when you let go."
  - Blocked-drag toast: "That site won't share the image. Right-click it, Copy image, then press Ctrl+V here."
  - Prompt subtitle second line: "Or press Ctrl+V to paste, or click Open image."
- JavaScript only in `web/shell.html`: a hidden file input plus a `paste` listener, about 30 lines. They write to `/tmp/filedrop/pick-<n>/<name>` or `/tmp/filedrop/paste-<n>/clip.png` and call `_epi_web_open_path`.
- Link flags gain `-sFETCH=1` and `_epi_web_open_path` in `EXPORTED_FUNCTIONS`.
- Never delete a file that isn't under `/tmp/filedrop/` (`epi_drop_path_is_temp`).
- Work on branch `feat/draw-and-load`; never on main.

## Review Focus

1. **Huge pasted or fetched images** (a 50 MB PNG pasted, or a URL that streams a video): cap fetched/pasted bytes at 64 MB. Above that, show "Couldn't read that image" and never hang. Test: the Task 3 fetch-size guard is a pure function `epi_fetch_size_ok(size_t)` with a unit test.
2. **Degenerate strokes** (a click with no movement, all points identical, a fast flick of 3 points spanning 300 px, a stroke drawn back over itself): reject or produce a valid drawing, never NaN circles. Tests in Task 1.
3. **Interrupted draw mode** (a file dropped, a link hash change, or a window resize mid-stroke; Escape during the stroke): the stroke is abandoned cleanly and the new content wins, or the previous drawing returns on Escape. Checked in the browser in Task 2.
4. **Paste while typing:** paste with no image item (plain text) must not trigger a load or a toast. Checked in the browser in Task 3.
5. **Non-image drops of text** ("hello", a `javascript:` URL, a 2 MB data: URL that isn't an image): only http(s) and `data:image/` are fetched, everything else is ignored. Test: `epi_url_is_fetchable(const char*)` unit test in Task 3.

---

### Task 1: Stroke to drawing (core)

**Files:**
- Modify: `src/core/drawing.h`, `src/core/drawing.c`
- Test: `tests/test_drawing.c`, `tests/test_main.c`

**Interfaces:**
- Consumes: `epi_path_normalize`, `epi_path_resample`, `drawing_from_samples` (static, in drawing.c), `EpiPolyline` (trace.h).
- Produces: `EpiStatus epi_drawing_from_stroke(const EpiVec2 *pts, int n, EpiDrawing *out);`
  - pts are in window pixels, y down.
  - Returns `EPI_ERR_NO_EDGES` when the stroke is too short; out is zeroed on failure.
  - `from_image = false`.
  - Also produces `#define EPI_STROKE_MIN_POINTS 8`, `#define EPI_STROKE_MIN_LENGTH 40.0f`, `#define EPI_STROKE_CLOSE_FRACTION 0.05f`.

- [ ] **Step 1: Write the failing tests**
  - `test_stroke_circle_reproduces`:
    - 200 points on a circle of radius 100 px, ending 1 step short of the start.
    - Expect `EPI_OK` and `penup_count == 0`.
    - Evaluating 128 circles at 64 evenly spaced t gives points whose radius from the origin is within 1% of the mean radius.
  - `test_stroke_open_has_one_penup`:
    - An "S" of 100 points (two half-circles, end far from start).
    - Expect `EPI_OK` and `penup_count == 1`.
  - `test_stroke_too_short_rejected`:
    - 7 points spread over 100 px: `EPI_ERR_NO_EDGES`.
    - 20 points within 30 px total: `EPI_ERR_NO_EDGES`.
  - `test_stroke_identical_points_rejected`: 50 copies of (10,10) give `EPI_ERR_NO_EDGES`.
  - `test_stroke_sparse_flick_finite`:
    - 8 points on a 300 px line.
    - Expect `EPI_OK`, and every circle's radius and phase is finite.
- [ ] **Step 2: Run and see them fail.** Run `cmake --build build -j && ./build/tests/epi_tests`. Expected: build error, undefined `epi_drawing_from_stroke`.
- [ ] **Step 3: Implement.**
  - Compute the total length. Reject if `n < EPI_STROKE_MIN_POINTS` or the length is under `EPI_STROKE_MIN_LENGTH`.
  - Copy the points into an `EpiPolyline`. If `|last - first| <= EPI_STROKE_CLOSE_FRACTION * max(bbox w, h)`, append pts[0] so the closing leg is drawn.
  - Then normalize, resample to `EPI_SAMPLES`, and call `drawing_from_samples(..., false, out)`.
- [ ] **Step 4: Run.** Expected: all tests pass (48 + 5 = 53).
- [ ] **Step 5: Commit** `feat(core): turn a hand-drawn stroke into circles`.

### Task 2: Free draw mode

**Files:**
- Modify: `src/app.c`, `src/ui/ui.h`, `src/ui/ui.c`, `src/render/scene.h`, `src/render/scene.c`

**Interfaces:**
- Consumes: `epi_drawing_from_stroke` (Task 1).
- Produces:
  - `UiState.drawing_mode` (bool).
  - `UiActions.draw_pressed` and `UiActions.open_pressed` (Open is wired in Task 3; the button is added here).
  - `void scene_set_sketch(Scene *s, const EpiVec2 *pts_px, int n);` where n = 0 means no sketch. While n > 0 the scene draws only the sketch: the polyline in window pixels with the style's colours and glow, and no arms or trail.
- [ ] **Step 1:** Add Draw and Open image buttons to the top bar, in the group with Play/Pause. The `D` key toggles draw mode when ImGui doesn't want the keyboard. In draw mode, show the centred hint (Global Constraints copy) in place of the drop prompt.
- [ ] **Step 2:** Make `app.c` record the stroke. The App gets `EpiVec2 *stroke; int stroke_n, stroke_cap; bool stroking;`.
  - Left mouse button down (not taken by ImGui) while in draw mode starts a stroke. Mouse motion adds a point when it is 2 px or more from the last kept point. Button up finishes the stroke.
  - Touch arrives through SDL's touch-to-mouse events, so no extra code.
  - Coordinates are in window pixels times the pixel density, matching the scene's pixel space.
- [ ] **Step 3: Finishing the stroke.**
  - `EPI_OK`: show the drawing (as `show_drawing(a,&d,false)`), with Detail disabled, `image` freed, `drawing_mode = false`, and `show_prompt = false`.
  - `EPI_ERR_NO_EDGES`: toast "Draw a longer line" and stay in draw mode.
  - Escape, or pressing Draw again before the stroke is released: abandon the stroke and leave draw mode. The current drawing keeps showing, since it was never replaced.
  - A drop or open job, or a hash change, while in draw mode: leave draw mode first.
- [ ] **Step 4: Verify in the browser.** Draw a circle (it closes), an open squiggle (invisible return), and a tap ("Draw a longer line"). Press Escape mid-stroke. Drop an image mid-draw-mode. Resize mid-stroke. Copy a drawing's link and open it in a new tab.
- [ ] **Step 5: Commit** `feat(app): one-stroke free draw mode`.

### Task 3: Open, paste and drag from another tab

**Files:**
- Modify: `src/app.c`, `src/platform/web.h`, `src/platform/web.c`, `web/shell.html`, `CMakeLists.txt`, `src/ui/ui.c` (prompt subtitle)
- Modify: `src/core/image.h`, `src/core/image.c` (pure guards); Test: `tests/test_image.c`

**Interfaces:**
- Consumes:
  - `UiActions.open_pressed` (Task 2).
  - `start_job` / `run_job` (app.c).
  - `epi_image_from_memory`.
- Produces:
  - `bool epi_url_is_fetchable(const char *s);`: true only for strings starting `http://`, `https://` or `data:image/` (case-insensitive scheme). Leading and trailing whitespace and a trailing newline are tolerated.
  - `bool epi_fetch_size_ok(size_t n);`: `0 < n <= 64*1024*1024`.
  - Web: `EMSCRIPTEN_KEEPALIVE void epi_web_open_path(const char *path);`
  - App: a new job kind `JOB_BYTES` (owns a `unsigned char *job_bytes; size_t job_len`).
- [ ] **Step 1: Write the failing tests** `test_url_is_fetchable` and `test_fetch_size_ok`.
  - Fetchable: `"https://x/a.png"`, `" http://x/a.jpg\n"`, `"data:image/png;base64,AAAA"`.
  - Not fetchable: `"hello"`, `"javascript:alert(1)"`, `"data:text/html,x"`, `""`, `NULL`.
  - Size: 0 → false, 1 → true, 64 MiB → true, 64 MiB + 1 → false.
- [ ] **Step 2: Run and see them fail**, then implement them in `image.c`, then see them pass.
- [ ] **Step 3: Open image.**
  - Web: `open_pressed` calls `web_open_file_picker()`, which is `emscripten_run_script("document.getElementById('epi-file').click()")`. The click must happen inside the user gesture; ImGui button clicks are handled during the mouseup event's frame. If the browser blocks it, the shell also listens on the canvas `pointerup` for a pending-open flag. Use whichever proves to work, and ledger it.
  - Native: `SDL_ShowOpenFileDialog` with the filter `png;jpg;jpeg;gif;bmp`. Its callback pushes an `SDL_EVENT_USER` that carries an `SDL_strdup` of the path, and the app starts `JOB_DROP` for it. Never delete the user's file.
- [ ] **Step 4: Paste.**
  - Web: a `paste` listener on `document` takes the first `clipboardData.items` entry whose type starts with `image/`. If there is none, it returns and leaves the event alone. It reads the image with `getAsFile()` and `arrayBuffer()`, writes it to `/tmp/filedrop/paste-<n>/clip.png` and calls `_epi_web_open_path`.
  - Native: Ctrl+V (when ImGui doesn't want the keyboard) with `SDL_HasClipboardData("image/png")` copies `SDL_GetClipboardData` bytes into a `JOB_BYTES` job.
- [ ] **Step 5: Drag from another tab.**
  - `SDL_EVENT_DROP_TEXT`: if `epi_url_is_fetchable`, then on web `emscripten_fetch` with `EMSCRIPTEN_FETCH_LOAD_TO_MEMORY`. On success with `epi_fetch_size_ok(numBytes)`, copy the bytes into a `JOB_BYTES` job. On failure (status ≠ 200, or a CORS/network error), toast the blocked-drag copy.
  - Natively, a fetchable URL drop toasts the same copy. Anything else is ignored.
- [ ] **Step 6: Build.** Add `-sFETCH=1` and `_epi_web_open_path` to the Emscripten flags, and add the prompt subtitle line.
- [ ] **Step 7: Verify in the browser.**
  - Open image via the picker.
  - Paste an image blob: a dispatched `ClipboardEvent` with a `DataTransfer` holding a PNG file.
  - Paste plain text: nothing happens.
  - Drop text `https://upload.wikimedia.org/...png` (CORS-friendly) and see it trace.
  - Drop a URL from a host without CORS and see the toast.
  - Drop `"hello"`: ignored.
  - Native: run, and check that the Open dialog opens.
- [ ] **Step 8: Commit** `feat: open image button, paste, and drag images from other tabs`.

### Task 4: Docs and full verification

**Files:** `README.md`, `web/shell.html` (if needed)

- [ ] **Step 1:** Update the README feature list: Draw (`D`), Open image, Ctrl+V paste, drag from a tab (with the CORS note), and the JavaScript note: "two small listeners in web/shell.html; everything else is C".
- [ ] **Step 2:** Run the full native + web build with `ctest`. Expected: all tests pass, no warnings.
- [ ] **Step 3: Commit** `docs: free draw and loading`.
