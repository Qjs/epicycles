#include "ui/ui.h"

#include "core/controls.h"
#include "ui/fonts.h"
#include "ui/theme.h"

#define CIMGUI_DEFINE_ENUMS_AND_STRUCTS
#include "cimgui.h"
#include "cimgui_impl.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define TOAST_SECONDS 3.0
#define BODY_SIZE 17.0f
#define TITLE_SIZE 22.0f
#define PROMPT_SIZE 44.0f

static ImFont *s_body, *s_title;
static char s_toast[256];
static double s_toast_at = -100.0;
static int s_slider_circles = EPI_CIRCLES_DEFAULT;
static float s_slider_detail = 50.0f;
static bool s_slider_circles_active, s_slider_detail_active;

static const char *STYLE_NAMES[EPI_STYLE_COUNT] = {"Neon", "Rainbow", "Ink"};

static ImU32 rgba_u32(const float c[3], float a) {
    const unsigned r = (unsigned)lroundf(fminf(fmaxf(c[0], 0.0f), 1.0f) * 255.0f);
    const unsigned g = (unsigned)lroundf(fminf(fmaxf(c[1], 0.0f), 1.0f) * 255.0f);
    const unsigned b = (unsigned)lroundf(fminf(fmaxf(c[2], 0.0f), 1.0f) * 255.0f);
    const unsigned al = (unsigned)lroundf(fminf(fmaxf(a, 0.0f), 1.0f) * 255.0f);
    return al << 24 | b << 16 | g << 8 | r;
}

bool ui_init(SDL_Window *w, SDL_GLContext ctx) {
    igCreateContext(NULL);
    ImGuiIO *io = igGetIO_Nil();
    io->IniFilename = NULL;
    ImFontConfig *cfg = ImFontConfig_ImFontConfig();
    cfg->FontDataOwnedByAtlas = false;
    s_body = ImFontAtlas_AddFontFromMemoryTTF(io->Fonts, (void *)epi_font_body, (int)epi_font_body_size, BODY_SIZE,
                                              cfg, NULL);
    s_title = ImFontAtlas_AddFontFromMemoryTTF(io->Fonts, (void *)epi_font_title, (int)epi_font_title_size,
                                               TITLE_SIZE, cfg, NULL);
    ImFontConfig_destroy(cfg);
    if (s_body) {
        io->FontDefault = s_body;
    }
#ifdef __EMSCRIPTEN__
    const char *glsl = "#version 300 es";
#else
    const char *glsl = "#version 330 core";
#endif
    if (!ImGui_ImplSDL3_InitForOpenGL(w, ctx) || !ImGui_ImplOpenGL3_Init(glsl)) {
        return false;
    }
    theme_apply(EPI_STYLE_NEON);
    return true;
}

void ui_shutdown(void) {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    igDestroyContext(NULL);
}

bool ui_process_event(const SDL_Event *e) {
    ImGui_ImplSDL3_ProcessEvent(e);
    const ImGuiIO *io = igGetIO_Nil();
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
    case SDL_EVENT_TEXT_INPUT:
        return io->WantCaptureKeyboard;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_WHEEL:
        return io->WantCaptureMouse;
    default:
        return false;
    }
}

bool ui_wants_keyboard(void) {
    return igGetIO_Nil()->WantCaptureKeyboard;
}

void ui_toast(const char *msg) {
    snprintf(s_toast, sizeof s_toast, "%s", msg ? msg : "");
    s_toast_at = igGetTime();
}

/* Top-bar groups wrap onto the next row when they would not fit (widths from last frame). */
static float s_group_w[8];
static void group_begin(int i) {
    if (i > 0) {
        igSameLine(0.0f, 20.0f);
        if (igGetContentRegionAvail().x < s_group_w[i]) {
            igNewLine();
        }
    }
    igBeginGroup();
}
static void group_end(int i) {
    igEndGroup();
    s_group_w[i] = igGetItemRectSize().x;
}

static void circles_controls(UiState *st, UiActions *act) {
    char preview[32];
    snprintf(preview, sizeof preview, "%d", st->circles);
    igAlignTextToFramePadding();
    igText("Circles");
    igSameLine(0.0f, -1.0f);
    igSetNextItemWidth(72.0f);
    if (igBeginCombo("##circles", preview, 0)) {
        for (int i = 0; i < EPI_CIRCLE_PRESET_COUNT; ++i) {
            const int n = EPI_CIRCLE_PRESETS[i];
            char label[16];
            snprintf(label, sizeof label, "%d", n);
            const bool too_many = n > st->circles_max;
            igBeginDisabled(too_many);
            if (igSelectable_Bool(label, n == st->circles, 0, (ImVec2_c){0, 0})) {
                st->circles = n;
                act->circles_changed = true;
            }
            igEndDisabled();
            if (too_many) {
                igSetItemTooltip("the link holds %d circles", st->circles_max);
            }
        }
        igEndCombo();
    }
    igSameLine(0.0f, -1.0f);
    if (!s_slider_circles_active) {
        s_slider_circles = st->circles;
    }
    igSetNextItemWidth(130.0f);
    igSliderInt("##circles_slider", &s_slider_circles, 1, st->circles_max, "%d",
                ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
    s_slider_circles_active = igIsItemActive();
    if (igIsItemDeactivatedAfterEdit()) {
        st->circles = s_slider_circles;
        act->circles_changed = true;
    }
    igSetItemTooltip("More circles, more detail");
}

static void top_bar(UiState *st, UiActions *act) {
    const ImGuiViewport *vp = igGetMainViewport();
    igSetNextWindowPos(vp->Pos, ImGuiCond_Always, (ImVec2_c){0, 0});
    igSetNextWindowSize((ImVec2_c){vp->Size.x, 0.0f}, ImGuiCond_Always);
    igPushStyleVar_Float(ImGuiStyleVar_WindowRounding, 0.0f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize |
                                   ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing;
    if (igBegin("##topbar", NULL, flags)) {
        float accent[3];
        theme_accent(st->style, accent);
        group_begin(0);
        igPushFont(s_title, TITLE_SIZE);
        igTextColored((ImVec4_c){accent[0], accent[1], accent[2], 1.0f}, "Epicycles");
        igPopFont();
        group_end(0);

        group_begin(1);
        igAlignTextToFramePadding();
        igText("Style");
        igSameLine(0.0f, -1.0f);
        igSetNextItemWidth(100.0f);
        if (igBeginCombo("##style", STYLE_NAMES[st->style], 0)) {
            for (int i = 0; i < EPI_STYLE_COUNT; ++i) {
                if (igSelectable_Bool(STYLE_NAMES[i], (int)st->style == i, 0, (ImVec2_c){0, 0})) {
                    st->style = (EpiStyle)i;
                    act->style_changed = true;
                }
            }
            igEndCombo();
        }
        group_end(1);

        group_begin(2);
        circles_controls(st, act);
        group_end(2);

        group_begin(3);
        igBeginDisabled(!st->detail_enabled || st->busy);
        igAlignTextToFramePadding();
        igText("Detail");
        igSameLine(0.0f, -1.0f);
        if (!s_slider_detail_active) {
            s_slider_detail = st->detail * 100.0f;
        }
        igSetNextItemWidth(110.0f);
        igSliderFloat("##detail", &s_slider_detail, 0.0f, 100.0f, "%.0f%%", ImGuiSliderFlags_AlwaysClamp);
        s_slider_detail_active = igIsItemActive();
        if (igIsItemDeactivatedAfterEdit()) {
            st->detail = s_slider_detail / 100.0f;
            act->detail_released = true;
        }
        igEndDisabled();
        if (!st->detail_enabled) {
            igSetItemTooltip("Drop an image to trace it at a different detail");
        } else {
            igSetItemTooltip("More edges from the image (applies when you let go)");
        }
        group_end(3);

        group_begin(4);
        igAlignTextToFramePadding();
        igText("Speed");
        igSameLine(0.0f, -1.0f);
        igSetNextItemWidth(100.0f);
        igSliderFloat("##speed", &st->speed, 0.25f, 4.0f, "%.2fx", ImGuiSliderFlags_Logarithmic);
        group_end(4);

        group_begin(5);
        if (igButton("Open image", (ImVec2_c){0, 0})) {
            act->open_pressed = true;
        }
        igSameLine(0.0f, -1.0f);
        if (st->drawing_mode) {
            igPushStyleColor_Vec4(ImGuiCol_Button, igGetStyle()->Colors[ImGuiCol_ButtonActive]);
        }
        if (igButton("Draw", (ImVec2_c){0, 0})) {
            act->draw_pressed = true;
        }
        if (st->drawing_mode) {
            igPopStyleColor(1);
        }
        igSetItemTooltip("Draw one line with the mouse or a finger (D)");
        igSameLine(0.0f, -1.0f);
        if (igButton(st->playing ? "Pause" : "Play", (ImVec2_c){64.0f, 0.0f})) {
            st->playing = !st->playing;
        }
        group_end(5);

        group_begin(6); /* its own group so it can wrap on a phone */
        if (igButton("Copy link", (ImVec2_c){0, 0})) {
            act->copy_link = true;
        }
        igSameLine(0.0f, -1.0f);
        if (igButton("How it works", (ImVec2_c){0, 0})) {
            st->show_help = !st->show_help;
        }
        group_end(6);
    }
    igEnd();
    igPopStyleVar(1);
}

static void help_panel(UiState *st) {
    if (!st->show_help) {
        return;
    }
    const ImGuiViewport *vp = igGetMainViewport();
    igSetNextWindowPos((ImVec2_c){vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y * 0.5f}, ImGuiCond_Appearing,
                       (ImVec2_c){0.5f, 0.5f});
    igSetNextWindowSize((ImVec2_c){fminf(520.0f, vp->Size.x - 24.0f), 0.0f}, ImGuiCond_Always);
    if (igBegin("How it works", &st->show_help,
                ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoResize)) {
        igTextWrapped("Any closed drawing can be traced by one point travelling once around a loop.");
        igSpacing();
        igTextWrapped("That motion can be built by chaining circles tip to tail, each spinning a whole number of "
                      "times per loop. The pen sits on the tip of the last one.");
        igSpacing();
        igTextWrapped("The Fast Fourier Transform reads 4096 points along the drawing and works out every circle's "
                      "size and starting angle.");
        igSpacing();
        igTextWrapped("The biggest circles set the rough shape; the small, fast ones add the detail. Fewer circles "
                      "give a smoother, simpler drawing.");
        igSpacing();
        igTextWrapped("For an image, edge detection finds the outlines, they are traced into strokes, and the strokes "
                      "are joined into one loop. Faint lines are the pen jumping between strokes.");
        igSpacing();
        igTextDisabled("z(t) = sum over k of  r_k * e^(i (2 pi k t + phase_k))");
        igSpacing();
        igTextDisabled("Your image never leaves your browser.");
    }
    igEnd();
}

/* Centred text, shrunk if needed to fit 92% of the window width (phones). */
static void overlay_text(ImDrawList *dl, ImFont *font, float size, float cx, float y, const char *text, ImU32 col) {
    igPushFont(font, size);
    ImVec2_c ts = igCalcTextSize(text, NULL, false, -1.0f);
    igPopFont();
    const float max_w = igGetMainViewport()->Size.x * 0.92f;
    if (ts.x > max_w && ts.x > 0.0f) {
        size *= max_w / ts.x;
        ts.x = max_w;
    }
    ImDrawList_AddText_FontPtr(dl, font, size, (ImVec2_c){cx - ts.x * 0.5f, y}, col, text, NULL, 0.0f, NULL);
}

static void overlays(const UiState *st) {
    const ImGuiViewport *vp = igGetMainViewport();
    ImDrawList *dl = igGetForegroundDrawList_ViewportPtr(NULL);
    const float cx = vp->Pos.x + vp->Size.x * 0.5f;
    const double now = igGetTime();
    float accent[3], text[3];
    theme_accent(st->style, accent);
    theme_text(st->style, text);

    if (st->busy) {
        overlay_text(dl, s_title, PROMPT_SIZE, cx, vp->Pos.y + vp->Size.y * 0.45f, "Tracing...",
                     rgba_u32(accent, 0.95f));
    } else if (st->drawing_mode && !st->sketching && st->drop_hover <= 0.01f) {
        const float pulse = 0.55f + 0.25f * (float)sin(now * 2.2);
        const float y = vp->Pos.y + vp->Size.y * 0.44f;
        overlay_text(dl, s_title, PROMPT_SIZE, cx, y, "Draw one line.", rgba_u32(accent, pulse));
        overlay_text(dl, s_body, BODY_SIZE, cx, y + PROMPT_SIZE + 6.0f, "The circles start when you let go.",
                     rgba_u32(text, 0.75f));
    } else if (st->show_prompt || st->drop_hover > 0.01f) {
        const float pulse = 0.45f + 0.25f * (float)sin(now * 2.2);
        const float a = pulse + (1.0f - pulse) * st->drop_hover;
        const float y = vp->Pos.y + vp->Size.y * 0.44f;
        overlay_text(dl, s_title, PROMPT_SIZE, cx, y, st->touch ? "Open an image" : "Drop an image anywhere",
                     rgba_u32(accent, a));
        overlay_text(dl, s_body, BODY_SIZE, cx, y + PROMPT_SIZE + 6.0f,
                     "PNG, JPEG, GIF or BMP. It never leaves your browser.", rgba_u32(text, 0.55f * a + 0.2f));
        overlay_text(dl, s_body, BODY_SIZE, cx, y + PROMPT_SIZE + BODY_SIZE + 12.0f,
                     st->touch ? "Or tap Draw to sketch your own." : "Or press Ctrl+V to paste, or click Open image.",
                     rgba_u32(text, 0.55f * a + 0.2f));
    }

    const double age = now - s_toast_at;
    if (s_toast[0] && age < TOAST_SECONDS) {
        const float a = (float)fmin(1.0, (TOAST_SECONDS - age) / 0.6);
        const float pad = 12.0f, wrap = vp->Size.x - 4.0f * pad; /* long toasts wrap on phones */
        igPushFont(s_body, BODY_SIZE);
        const ImVec2_c ts = igCalcTextSize(s_toast, NULL, false, wrap);
        igPopFont();
        const float y = vp->Pos.y + vp->Size.y - 40.0f - ts.y;
        const ImVec4 bg = igGetStyle()->Colors[ImGuiCol_WindowBg];
        const float bgc[3] = {bg.x, bg.y, bg.z};
        ImDrawList_AddRectFilled(dl, (ImVec2_c){cx - ts.x * 0.5f - pad, y - pad * 0.6f},
                                 (ImVec2_c){cx + ts.x * 0.5f + pad, y + ts.y + pad * 0.6f}, rgba_u32(bgc, 0.92f * a),
                                 10.0f, 0);
        ImDrawList_AddText_FontPtr(dl, s_body, BODY_SIZE, (ImVec2_c){cx - ts.x * 0.5f, y}, rgba_u32(text, a), s_toast,
                                   NULL, wrap, NULL);
    }
}

UiActions ui_frame(UiState *st) {
    UiActions act = {0};
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    igNewFrame();
    if (st->show_ui) {
        top_bar(st, &act);
        help_panel(st);
    }
    overlays(st);
    return act;
}

void ui_render(void) {
    igRender();
    ImGui_ImplOpenGL3_RenderDrawData(igGetDrawData());
}
