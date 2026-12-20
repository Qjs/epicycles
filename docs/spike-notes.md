# Platform spike (Task 1), 2026-12-20

Emscripten 5.0.0, SDL3 via `--use-port=sdl3`, cimgui 1.93 (docking) at 5d7cc7e.

1. **cimgui C backends (`cimgui_impl.cpp`, SDL3 + OpenGL3/ES3) from C: works**, native and web.
   Needs the backends compiled with `IMGUI_IMPL_API=extern "C"` (as cimgui's own CMake does),
   otherwise `cimgui_impl.h` conflicts with the C++ declarations. No C++ shim needed.
2. **SDL3 file drop on web: works.** A drop on the canvas gives DROP_BEGIN, DROP_POSITION,
   DROP_FILE `/tmp/filedrop/<n>/<name>` (readable with `SDL_LoadFile`, correct size) and
   DROP_COMPLETE. `-sFORCE_FILESYSTEM` is not needed, but SDL's drop JS calls `_free`, so the
   link needs `-sEXPORTED_FUNCTIONS=_main,_malloc,_free`. No hand-written JS.
3. **`SDL_SetClipboardText` on the frame after a click: returns success** on web. The browser
   pane refused clipboard *read* permission, so the content itself was not read back here;
   confirm by pasting in a real browser. No fallback applied.
