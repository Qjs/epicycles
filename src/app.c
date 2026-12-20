/* Task 1 platform spike: cimgui C backends, SDL drop, clipboard. Replaced in Task 10. */
#include "app.h"

#include <SDL3/SDL.h>

#define CIMGUI_DEFINE_ENUMS_AND_STRUCTS
#include "cimgui.h"
#include "cimgui_impl.h"

#include "core/drawing.h"
#include "render/gl.h"
#include "render/scene.h"

#include <stdlib.h>

struct App {
    SDL_Window *window;
    SDL_GLContext gl;
    bool copy_pending;
    bool running;
    Scene *scene;
    EpiDrawing demo;
    Uint64 last;
};

App *app_create(int argc, char **argv) {
    (void)argc;
    (void)argv;
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return NULL;
    }
#ifdef __EMSCRIPTEN__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    const char *glsl = "#version 300 es";
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    const char *glsl = "#version 330 core";
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    App *a = calloc(1, sizeof *a);
    if (!a) {
        return NULL;
    }
    a->window = SDL_CreateWindow("Epicycles", 1280, 800,
                                 SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!a->window) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        free(a);
        return NULL;
    }
    a->gl = SDL_GL_CreateContext(a->window);
    if (!a->gl) {
        SDL_Log("SDL_GL_CreateContext failed: %s", SDL_GetError());
        SDL_DestroyWindow(a->window);
        free(a);
        return NULL;
    }
    SDL_GL_MakeCurrent(a->window, a->gl);
    SDL_GL_SetSwapInterval(1);

    if (!gl_load()) {
        return NULL;
    }
    a->scene = scene_create();
    epi_drawing_demo(&a->demo);
    scene_set_drawing(a->scene, &a->demo);
    a->last = SDL_GetTicksNS();
    igCreateContext(NULL);
    if (!ImGui_ImplSDL3_InitForOpenGL(a->window, a->gl) || !ImGui_ImplOpenGL3_Init(glsl)) {
        SDL_Log("cimgui backend init failed");
        return NULL;
    }
    a->running = true;
    return a;
}

static void handle_event(App *a, const SDL_Event *e) {
    ImGui_ImplSDL3_ProcessEvent(e);
    switch (e->type) {
    case SDL_EVENT_QUIT:
        a->running = false;
        break;
    case SDL_EVENT_KEY_DOWN:
        if (e->key.key >= SDLK_1 && e->key.key <= SDLK_3) {
            scene_set_style(a->scene, (EpiStyle)(e->key.key - SDLK_1));
        }
        break;
    case SDL_EVENT_DROP_BEGIN:
        SDL_Log("probe: DROP_BEGIN");
        break;
    case SDL_EVENT_DROP_POSITION:
        SDL_Log("probe: DROP_POSITION %.0f,%.0f", (double)e->drop.x, (double)e->drop.y);
        break;
    case SDL_EVENT_DROP_COMPLETE:
        SDL_Log("probe: DROP_COMPLETE");
        break;
    case SDL_EVENT_DROP_FILE: {
        size_t size = 0;
        void *data = SDL_LoadFile(e->drop.data, &size);
        SDL_Log("probe: DROP_FILE %s (%zu bytes, %s)", e->drop.data, size, data ? "read ok" : SDL_GetError());
        SDL_free(data);
        break;
    }
    default:
        break;
    }
}

bool app_frame(App *a) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        handle_event(a, &e);
    }
    if (a->copy_pending) {
        a->copy_pending = false;
        bool ok = SDL_SetClipboardText("epicycles clipboard probe");
        SDL_Log("probe: clipboard %s", ok ? "ok" : SDL_GetError());
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    igNewFrame();
    igBegin("Probe", NULL, 0);
    igText("Drop a file anywhere; watch the log.");
    if (igButton("Copy test", (ImVec2_c){0, 0})) {
        a->copy_pending = true;
    }
    igEnd();
    igRender();

    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(a->window, &w, &h);
    const Uint64 now = SDL_GetTicksNS();
    const float dt = (float)((double)(now - a->last) / 1e9);
    a->last = now;
    {
        static int lw, lh;
        if (w != lw || h != lh) {
            int ww, wh;
            SDL_GetWindowSize(a->window, &ww, &wh);
            SDL_Log("probe: pixels %dx%d window %dx%d density %.2f", w, h, ww, wh, (double)SDL_GetWindowPixelDensity(a->window));
            lw = w, lh = h;
        }
    }
    scene_resize(a->scene, w, h, SDL_GetWindowPixelDensity(a->window));
    scene_update(a->scene, dt, 1.0f, true);
    scene_render(a->scene);
    ImGui_ImplOpenGL3_RenderDrawData(igGetDrawData());
    SDL_GL_SwapWindow(a->window);
    return a->running;
}

void app_destroy(App *a) {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    igDestroyContext(NULL);
    SDL_GL_DestroyContext(a->gl);
    SDL_DestroyWindow(a->window);
    free(a);
    SDL_Quit();
}
