#include "app.h"

#include "core/controls.h"
#include "core/drawing.h"
#include "core/edges.h"
#include "core/image.h"
#include "core/share.h"
#include "platform/web.h"
#include "render/gl.h"
#include "render/scene.h"
#include "ui/theme.h"
#include "ui/ui.h"

#include <SDL3/SDL.h>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#include <emscripten/fetch.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { JOB_NONE, JOB_DROP, JOB_BYTES, JOB_RETRACE } JobKind;

struct App {
    SDL_Window *window;
    SDL_GLContext gl;
    Scene *scene;
    EpiDrawing drawing;
    EpiGray image;      /* kept so Detail can re-trace */
    UiState ui;
    float drop_target;
    JobKind job;
    char *job_path;     /* dropped file, removed after decoding */
    unsigned char *job_bytes; /* pasted or fetched image (JOB_BYTES), owned */
    size_t job_len;
    int job_wait;       /* frames to show "Tracing..." before the work runs */
    Uint64 last;
    bool running;
    char last_hash[16384]; /* last hash seen or written, to notice pasted links */
    float hash_poll;
    EpiVec2 *stroke;       /* free-draw points, window pixels */
    int stroke_n, stroke_cap;
    char copy_msg[160];    /* toast for when the link reaches the clipboard */
    EpiLoadGen load_gen;   /* bumped by anything that replaces what is shown; stale downloads are dropped */
    bool fetch_pending;    /* a dragged link is downloading */
    bool job_from_url;     /* the JOB_BYTES job came from a dragged link */
};

static App *s_app;           /* for callbacks from the page and from async fetches/dialogs */
static Uint32 s_open_event;  /* SDL user event: data1 = SDL_strdup'd path chosen in the native dialog */

static const char *const BLOCKED_DRAG = EPI_MSG_BLOCKED_DRAG;

/* Something new is about to be shown: any download still running no longer matters. */
static void supersede(App *a) {
    epi_load_next(&a->load_gen);
    a->fetch_pending = false;
}

static void show_drawing(App *a, EpiDrawing *d, bool from_link) {
    epi_drawing_free(&a->drawing);
    a->drawing = *d;
    memset(d, 0, sizeof *d);
    a->ui.circles = EPI_CIRCLES_DEFAULT;
    a->ui.circles_max = from_link ? a->drawing.circle_count : EPI_CIRCLES_MAX;
    if (a->ui.circles > a->ui.circles_max) {
        a->ui.circles = a->ui.circles_max;
    }
    a->ui.link_mode = from_link;
    a->ui.detail_enabled = a->drawing.from_image;
    scene_set_drawing(a->scene, &a->drawing);
    scene_set_circles(a->scene, a->ui.circles);
}

static void show_demo(App *a) {
    EpiDrawing d;
    epi_drawing_demo(&d);
    epi_gray_free(&a->image);
    show_drawing(a, &d, false);
    a->ui.show_prompt = true;
}

/* Leave free draw, dropping any unfinished stroke; the current drawing shows again. */
static void end_draw_mode(App *a) {
    a->ui.drawing_mode = false;
    a->ui.sketching = false;
    a->stroke_n = 0;
    scene_set_sketch(a->scene, false, NULL, 0);
}

static void begin_draw_mode(App *a) {
    end_draw_mode(a);
    supersede(a);
    a->ui.drawing_mode = true;
    a->ui.show_help = false;
    scene_set_sketch(a->scene, true, a->stroke, 0);
}

static void stroke_add(App *a, float x, float y) {
    const float d = SDL_GetWindowPixelDensity(a->window);
    const EpiVec2 p = {x * d, y * d};
    if (a->stroke_n > 0) {
        const EpiVec2 q = a->stroke[a->stroke_n - 1];
        if ((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y) < 4.0f * d * d) {
            return; /* closer than 2 px to the last kept point */
        }
    }
    if (a->stroke_n == a->stroke_cap) {
        const int cap = a->stroke_cap ? a->stroke_cap * 2 : 1024;
        if (cap > 1 << 20) {
            return; /* a million points is plenty */
        }
        EpiVec2 *np = realloc(a->stroke, (size_t)cap * sizeof *np);
        if (!np) {
            return;
        }
        a->stroke = np;
        a->stroke_cap = cap;
    }
    a->stroke[a->stroke_n++] = p;
    scene_set_sketch(a->scene, true, a->stroke, a->stroke_n);
}

static void finish_stroke(App *a) {
    a->ui.sketching = false;
    EpiDrawing d;
    const EpiStatus st = epi_drawing_from_stroke(a->stroke, a->stroke_n, &d);
    if (st == EPI_OK) {
        end_draw_mode(a);
        epi_gray_free(&a->image);
        show_drawing(a, &d, false);
        a->ui.show_prompt = false;
    } else {
        a->stroke_n = 0;
        scene_set_sketch(a->scene, true, a->stroke, 0);
        ui_toast(st == EPI_ERR_NO_EDGES ? "Draw a longer line" : "Couldn't make that drawing");
    }
}

/* Delete SDL's web temp copy of a dropped file; a native drop is the user's file and stays. */
static void drop_cleanup(const char *path) {
#ifdef __EMSCRIPTEN__
    if (epi_drop_path_is_temp(path)) {
        SDL_RemovePath(path);
    }
#else
    (void)path;
#endif
}

static void apply_style(App *a, EpiStyle st) {
    a->ui.style = st;
    scene_set_style(a->scene, st);
    theme_apply(st);
}

/* Show the drawing in a link payload. Returns false (and changes nothing) if it is broken. */
static bool load_link(App *a, const char *payload) {
    EpiShare share;
    if (!epi_share_decode(payload, &share)) {
        return false;
    }
    EpiDrawing d;
    const EpiStyle st = share.style;
    if (!epi_drawing_from_share(&share, &d)) {
        epi_share_free(&share);
        return false;
    }
    end_draw_mode(a);
    supersede(a);
    epi_gray_free(&a->image);
    show_drawing(a, &d, true);
    a->ui.circles = a->ui.circles_max; /* a link shows exactly what was shared */
    scene_set_circles(a->scene, a->ui.circles);
    a->ui.show_prompt = false;
    apply_style(a, st);
    return true;
}

static void check_hash(App *a, bool startup) {
    char *hash = SDL_malloc(sizeof a->last_hash);
    if (!hash) {
        return;
    }
    const bool have = web_read_hash(hash, sizeof a->last_hash);
    if (have && strcmp(hash, a->last_hash) != 0) {
        SDL_strlcpy(a->last_hash, hash, sizeof a->last_hash);
        if (!load_link(a, hash)) {
            if (startup) {
                show_demo(a);
            }
            ui_toast("That link looks broken");
        }
    }
    SDL_free(hash);
}

static void copy_finished(App *a, WebCopyResult r) {
    if (r == WEB_COPY_COPIED) {
        ui_toast(a->copy_msg);
    } else if (r == WEB_COPY_FAILED) {
        ui_toast("Couldn't copy. The link is in the address bar.");
    } /* shared or cancelled: the share sheet already told them; pending: wait for the page */
}

#ifdef __EMSCRIPTEN__
/* The page reports how the link went: WebCopyResult values. */
EMSCRIPTEN_KEEPALIVE void epi_web_copy_done(int result) {
    if (s_app && result >= WEB_COPY_FAILED && result <= WEB_COPY_CANCELLED) {
        copy_finished(s_app, (WebCopyResult)result);
    }
}
#endif

static void copy_link(App *a) {
    const int n = scene_circles(a->scene);
    const size_t cap = 16384;
    char *payload = SDL_malloc(cap);
    char *url = SDL_malloc(cap + 1024);
    char base[1024];
    if (!payload || !url) {
        SDL_free(payload);
        SDL_free(url);
        return;
    }
    const size_t len = epi_share_encode(a->ui.style, a->drawing.circles, n, a->drawing.penups,
                                        a->drawing.penup_count, payload, cap);
    if (len > 0 && web_page_base(base, sizeof base)) {
        snprintf(url, cap + 1024, "%s#%s", base, payload);
        web_set_hash(payload);
        SDL_strlcpy(a->last_hash, payload, sizeof a->last_hash);
        if (strlen(url) > 2000) {
            snprintf(a->copy_msg, sizeof a->copy_msg,
                     "Link copied: %d circles. long link: some chat apps may cut it off", n);
        } else {
            snprintf(a->copy_msg, sizeof a->copy_msg, "Link copied: %d circles", n);
        }
        copy_finished(a, web_copy_text(url));
    }
    SDL_free(payload);
    SDL_free(url);
}

static void toast_status(EpiStatus st, bool from_url) {
    ui_toast(epi_load_error_message(st, from_url));
}

static void run_job(App *a) {
    if (a->job == JOB_DROP || a->job == JOB_BYTES) {
        EpiGray g;
        EpiStatus st;
        if (a->job == JOB_DROP) {
            st = epi_image_load_file(a->job_path, EPI_MAX_IMAGE_SIDE, &g);
            drop_cleanup(a->job_path);
            SDL_free(a->job_path);
            a->job_path = NULL;
        } else {
            st = epi_image_from_memory(a->job_bytes, a->job_len, EPI_MAX_IMAGE_SIDE, &g);
            SDL_free(a->job_bytes);
            a->job_bytes = NULL;
            a->job_len = 0;
        }
        if (st == EPI_OK) {
            EpiDrawing d;
            st = epi_pipeline_run(&g, a->ui.detail, &d);
            if (st == EPI_OK) {
                epi_gray_free(&a->image);
                a->image = g;
                show_drawing(a, &d, false);
                a->ui.show_prompt = false;
            } else {
                epi_gray_free(&g);
            }
        }
        if (st != EPI_OK) {
            toast_status(st, a->job == JOB_BYTES && a->job_from_url);
        }
    } else if (a->job == JOB_RETRACE && a->image.px) {
        EpiDrawing d;
        const EpiStatus st = epi_pipeline_run(&a->image, a->ui.detail, &d);
        if (st == EPI_OK) {
            const int keep = a->ui.circles;
            show_drawing(a, &d, false);
            a->ui.circles = keep;
            scene_set_circles(a->scene, keep);
        } else {
            toast_status(st, false);
        }
    }
    a->job = JOB_NONE;
    a->job_from_url = false;
}

static void start_job(App *a, JobKind kind, const char *path) {
    end_draw_mode(a);
    if (kind != JOB_RETRACE) {
        supersede(a);
    }
    a->job_from_url = false;
    if (a->job_path) { /* a newer drop replaces one that has not run yet */
        drop_cleanup(a->job_path);
        SDL_free(a->job_path);
        a->job_path = NULL;
    }
    SDL_free(a->job_bytes);
    a->job_bytes = NULL;
    a->job_len = 0;
    a->job = kind;
    a->job_path = path ? SDL_strdup(path) : NULL;
    a->job_wait = 2;
}

/* Takes ownership of bytes (SDL_malloc'd). */
static void start_bytes_job(App *a, unsigned char *bytes, size_t len) {
    if (!epi_fetch_size_ok(len)) {
        SDL_free(bytes);
        ui_toast("Couldn't read that image");
        return;
    }
    start_job(a, JOB_BYTES, NULL);
    a->job_bytes = bytes;
    a->job_len = len;
}

#ifdef __EMSCRIPTEN__
/* Called by the page after it copies a picked or pasted image into the file system. */
EMSCRIPTEN_KEEPALIVE void epi_web_open_path(const char *path) {
    if (s_app && path) {
        start_job(s_app, JOB_DROP, path);
    }
}

typedef struct {
    unsigned id;  /* load generation when the download started */
    bool closing; /* we are aborting it ourselves: ignore the onerror that close() fires */
} FetchCtx;

static void fetch_failed(FetchCtx *c, const char *msg) {
    if (s_app && epi_load_current(&s_app->load_gen, c->id)) {
        s_app->fetch_pending = false;
        ui_toast(msg);
    }
}

static void fetch_progress(emscripten_fetch_t *f) {
    FetchCtx *c = f->userData;
    if (!c->closing && epi_fetch_too_big(f->totalBytes, f->dataOffset + f->numBytes)) {
        fetch_failed(c, "Couldn't read that image");
        c->closing = true;
        emscripten_fetch_close(f); /* aborts the download; calls fetch_done synchronously */
        free(c);
    }
}

static void fetch_done(emscripten_fetch_t *f) {
    FetchCtx *c = f->userData;
    if (c->closing) {
        return; /* fetch_progress is closing it */
    }
    const bool ok = f->status == 200 && epi_fetch_size_ok((size_t)f->numBytes);
    if (!ok) {
        fetch_failed(c, BLOCKED_DRAG);
    } else if (s_app && epi_load_current(&s_app->load_gen, c->id)) {
        unsigned char *copy = SDL_malloc((size_t)f->numBytes);
        if (copy) {
            memcpy(copy, f->data, (size_t)f->numBytes);
            start_bytes_job(s_app, copy, (size_t)f->numBytes);
            s_app->job_from_url = true;
        } else {
            fetch_failed(c, "Couldn't read that image");
        }
    }
    free(c);
    emscripten_fetch_close(f);
}

static void fetch_url(App *a, const char *url) {
    while (*url == ' ' || *url == '\t' || *url == '\n' || *url == '\r') {
        ++url;
    }
    char *u = SDL_strdup(url);
    FetchCtx *c = malloc(sizeof *c);
    if (!u || !c) {
        SDL_free(u);
        free(c);
        return;
    }
    for (size_t n = strlen(u); n > 0 && SDL_isspace((unsigned char)u[n - 1]); --n) {
        u[n - 1] = '\0';
    }
    end_draw_mode(a);
    supersede(a);
    c->id = a->load_gen.gen;
    c->closing = false;
    a->fetch_pending = true; /* "Tracing..." while it downloads */
    emscripten_fetch_attr_t attr;
    emscripten_fetch_attr_init(&attr);
    strcpy(attr.requestMethod, "GET");
    attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY;
    attr.timeoutMSecs = 20000;
    attr.userData = c;
    attr.onsuccess = fetch_done;
    attr.onerror = fetch_done;
    attr.onprogress = fetch_progress;
    emscripten_fetch(&attr, u);
    SDL_free(u);
}

/* Called by the page when a picked or pasted file is too big or can't be read. */
EMSCRIPTEN_KEEPALIVE void epi_web_open_failed(void) {
    ui_toast("Couldn't read that image");
}
#else
static void SDLCALL dialog_done(void *userdata, const char *const *files, int filter) {
    (void)userdata;
    (void)filter;
    if (files && files[0]) { /* may run on another thread: hand the path to the main loop */
        SDL_Event e;
        SDL_zero(e);
        e.type = s_open_event;
        e.user.data1 = SDL_strdup(files[0]);
        if (!e.user.data1 || !SDL_PushEvent(&e)) {
            SDL_free(e.user.data1);
        }
    }
}
#endif

static void open_image(App *a) {
#ifdef __EMSCRIPTEN__
    (void)a;
    web_open_file_picker();
#else
    static const SDL_DialogFileFilter filters[] = {{"Images", "png;jpg;jpeg;gif;bmp"}};
    SDL_ShowOpenFileDialog(dialog_done, NULL, a->window, filters, 1, NULL, false);
#endif
}

static void paste_image(App *a) {
#ifdef __EMSCRIPTEN__
    (void)a; /* the page's paste listener handles it */
#else
    static const char *const mimes[] = {"image/png", "image/jpeg", "image/bmp", "image/gif"};
    for (size_t i = 0; i < SDL_arraysize(mimes); ++i) {
        if (SDL_HasClipboardData(mimes[i])) {
            size_t len = 0;
            void *bytes = SDL_GetClipboardData(mimes[i], &len);
            if (bytes) {
                start_bytes_job(a, bytes, len);
            }
            return;
        }
    }
#endif
}

static void drop_text(App *a, const char *text) {
    if (!epi_url_is_fetchable(text)) {
        return;
    }
#ifdef __EMSCRIPTEN__
    fetch_url(a, text);
#else
    (void)a;
    ui_toast(BLOCKED_DRAG);
#endif
}

App *app_create(int argc, char **argv) {
    web_init(argc, argv);
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return NULL;
    }
#ifdef __EMSCRIPTEN__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    App *a = calloc(1, sizeof *a);
    if (!a) {
        return NULL;
    }
    a->window = SDL_CreateWindow("Epicycles", 1280, 800,
                                 SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    a->gl = a->window ? SDL_GL_CreateContext(a->window) : NULL;
    if (!a->gl || !gl_load()) {
        SDL_Log("window/GL setup failed: %s", SDL_GetError());
        free(a);
        return NULL;
    }
    SDL_GL_MakeCurrent(a->window, a->gl);
    SDL_GL_SetSwapInterval(1);

    a->scene = scene_create();
    if (!a->scene || !ui_init(a->window, a->gl)) {
        SDL_Log("renderer/UI setup failed");
        free(a);
        return NULL;
    }
    a->ui = (UiState){.style = EPI_STYLE_NEON,
                      .circles = EPI_CIRCLES_DEFAULT,
                      .circles_max = EPI_CIRCLES_MAX,
                      .detail = EPI_DETAIL_DEFAULT,
                      .speed = 1.0f,
                      .playing = true,
                      .show_ui = true,
                      .touch = web_is_touch()};
    s_app = a;
    s_open_event = SDL_RegisterEvents(1);
    show_demo(a);
    check_hash(a, true);
    a->last = SDL_GetTicksNS();
    a->running = true;
    return a;
}

static void handle_event(App *a, const SDL_Event *e) {
    const bool ui_took = ui_process_event(e);
    switch (e->type) {
    case SDL_EVENT_QUIT:
        a->running = false;
        break;
    case SDL_EVENT_KEY_DOWN:
        if (ui_took || e->key.repeat) {
            break;
        }
        if (e->key.key == SDLK_TAB || e->key.key == SDLK_H) {
            a->ui.show_ui = !a->ui.show_ui;
        } else if (e->key.key == SDLK_SPACE) {
            a->ui.playing = !a->ui.playing;
        } else if (e->key.key == SDLK_D) {
            if (a->ui.drawing_mode) {
                end_draw_mode(a);
            } else {
                begin_draw_mode(a);
            }
        } else if (e->key.key == SDLK_ESCAPE && a->ui.drawing_mode) {
            end_draw_mode(a);
        } else if (e->key.key == SDLK_V && (e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI))) {
            paste_image(a);
        }
        break;
    case SDL_EVENT_DROP_TEXT:
        a->drop_target = 0.0f;
        drop_text(a, e->drop.data);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (a->ui.drawing_mode && !ui_took && e->button.button == SDL_BUTTON_LEFT) {
            a->stroke_n = 0;
            a->ui.sketching = true;
            stroke_add(a, e->button.x, e->button.y);
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (a->ui.sketching) {
            stroke_add(a, e->motion.x, e->motion.y);
            if (!(e->motion.state & SDL_BUTTON_LMASK)) {
                finish_stroke(a); /* the release happened where we could not see it */
            }
        }
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        if (a->ui.sketching) {
            finish_stroke(a);
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (a->ui.sketching && e->button.button == SDL_BUTTON_LEFT) {
            stroke_add(a, e->button.x, e->button.y);
            finish_stroke(a);
        }
        break;
    case SDL_EVENT_DROP_BEGIN:
    case SDL_EVENT_DROP_POSITION:
        a->drop_target = 1.0f;
        break;
    case SDL_EVENT_DROP_COMPLETE:
        a->drop_target = 0.0f;
        break;
    case SDL_EVENT_DROP_FILE:
        a->drop_target = 0.0f;
        if (e->drop.data) {
            start_job(a, JOB_DROP, e->drop.data);
        }
        break;
    default:
        if (s_open_event != 0 && e->type == s_open_event) {
            if (e->user.data1) {
                start_job(a, JOB_DROP, e->user.data1); /* a native path: drop_cleanup never deletes it */
            }
            SDL_free(e->user.data1);
        }
        break;
    }
}

bool app_frame(App *a) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        handle_event(a, &e);
    }
    const Uint64 now = SDL_GetTicksNS();
    float dt = (float)((double)(now - a->last) / 1e9);
    dt = dt > 0.1f ? 0.1f : dt; /* a background tab can stall for seconds */
    a->last = now;

    if (a->job != JOB_NONE && --a->job_wait < 0) {
        run_job(a);
    }
    a->ui.busy = a->job != JOB_NONE || a->fetch_pending;
    a->ui.drop_hover += (a->drop_target - a->ui.drop_hover) * SDL_min(1.0f, dt * 10.0f);

    const UiActions act = ui_frame(&a->ui);
    if (act.style_changed) {
        apply_style(a, a->ui.style);
    }
    if (act.copy_link) {
        copy_link(a);
    }
    if (act.open_pressed) {
        open_image(a);
    }
    if (act.draw_pressed) {
        if (a->ui.drawing_mode) {
            end_draw_mode(a);
        } else {
            begin_draw_mode(a);
        }
    }
    a->hash_poll += dt;
    if (a->hash_poll >= 1.0f) {
        a->hash_poll = 0.0f;
        check_hash(a, false);
    }
    if (act.circles_changed) {
        scene_set_circles(a->scene, a->ui.circles);
    }
    if (act.detail_released && a->image.px) {
        start_job(a, JOB_RETRACE, NULL);
    }

    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(a->window, &w, &h);
    scene_resize(a->scene, w, h, SDL_GetWindowPixelDensity(a->window));
    scene_set_drop_glow(a->scene, a->ui.drop_hover);
    scene_update(a->scene, dt, a->ui.speed, a->ui.playing);
    scene_render(a->scene);
    ui_render();
    SDL_GL_SwapWindow(a->window);
    return a->running;
}

void app_destroy(App *a) {
    ui_shutdown();
    scene_destroy(a->scene);
    epi_drawing_free(&a->drawing);
    epi_gray_free(&a->image);
    SDL_free(a->job_path);
    SDL_free(a->job_bytes);
    free(a->stroke);
    s_app = NULL;
    SDL_GL_DestroyContext(a->gl);
    SDL_DestroyWindow(a->window);
    free(a);
    SDL_Quit();
}
