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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { JOB_NONE, JOB_DROP, JOB_RETRACE } JobKind;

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
    int job_wait;       /* frames to show "Tracing..." before the work runs */
    Uint64 last;
    bool running;
    char last_hash[16384]; /* last hash seen or written, to notice pasted links */
    float hash_poll;
    EpiVec2 *stroke;       /* free-draw points, window pixels */
    int stroke_n, stroke_cap;
};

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
        web_copy_text(url);
        web_set_hash(payload);
        SDL_strlcpy(a->last_hash, payload, sizeof a->last_hash);
        char msg[160];
        if (strlen(url) > 2000) {
            snprintf(msg, sizeof msg, "Link copied: %d circles. long link: some chat apps may cut it off", n);
        } else {
            snprintf(msg, sizeof msg, "Link copied: %d circles", n);
        }
        ui_toast(msg);
    }
    SDL_free(payload);
    SDL_free(url);
}

static void toast_status(EpiStatus st) {
    ui_toast(st == EPI_ERR_NO_EDGES ? "No edges found, try more Detail" : "Couldn't read that image");
}

static void run_job(App *a) {
    if (a->job == JOB_DROP) {
        EpiGray g;
        EpiStatus st = epi_image_load_file(a->job_path, EPI_MAX_IMAGE_SIDE, &g);
        drop_cleanup(a->job_path);
        SDL_free(a->job_path);
        a->job_path = NULL;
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
            toast_status(st);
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
            toast_status(st);
        }
    }
    a->job = JOB_NONE;
    a->ui.busy = false;
}

static void start_job(App *a, JobKind kind, const char *path) {
    end_draw_mode(a);
    if (a->job_path) { /* a newer drop replaces one that has not run yet */
        drop_cleanup(a->job_path);
        SDL_free(a->job_path);
        a->job_path = NULL;
    }
    a->job = kind;
    a->job_path = path ? SDL_strdup(path) : NULL;
    a->job_wait = 2;
    a->ui.busy = true;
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
                      .show_ui = true};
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
        }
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
    a->ui.drop_hover += (a->drop_target - a->ui.drop_hover) * SDL_min(1.0f, dt * 10.0f);

    const UiActions act = ui_frame(&a->ui);
    if (act.style_changed) {
        apply_style(a, a->ui.style);
    }
    if (act.copy_link) {
        copy_link(a);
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
    free(a->stroke);
    SDL_GL_DestroyContext(a->gl);
    SDL_DestroyWindow(a->window);
    free(a);
    SDL_Quit();
}
