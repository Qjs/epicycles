#include "ui/theme.h"

#define CIMGUI_DEFINE_ENUMS_AND_STRUCTS
#include "cimgui.h"

typedef struct {
    float bg[4], frame[4], frame_hover[4], frame_active[4], text[3], text_dim[3], accent[3];
    bool light;
} Palette;

static const Palette PALETTES[EPI_STYLE_COUNT] = {
    [EPI_STYLE_NEON] = {{0.035f, 0.035f, 0.08f, 0.78f}, {0.10f, 0.11f, 0.22f, 0.90f}, {0.14f, 0.20f, 0.36f, 0.95f},
                        {0.16f, 0.30f, 0.45f, 1.0f}, {0.88f, 0.93f, 1.0f}, {0.50f, 0.55f, 0.70f},
                        {0.30f, 0.92f, 1.0f}, false},
    [EPI_STYLE_RAINBOW] = {{0.05f, 0.035f, 0.07f, 0.78f}, {0.15f, 0.10f, 0.20f, 0.90f}, {0.27f, 0.15f, 0.33f, 0.95f},
                           {0.40f, 0.18f, 0.42f, 1.0f}, {0.96f, 0.92f, 1.0f}, {0.62f, 0.55f, 0.70f},
                           {1.0f, 0.48f, 0.86f}, false},
    [EPI_STYLE_INK] = {{0.975f, 0.965f, 0.94f, 0.86f}, {0.90f, 0.885f, 0.85f, 1.0f}, {0.85f, 0.83f, 0.79f, 1.0f},
                       {0.78f, 0.76f, 0.72f, 1.0f}, {0.10f, 0.10f, 0.12f}, {0.45f, 0.45f, 0.48f},
                       {0.12f, 0.12f, 0.16f}, true},
};

static ImVec4_c v4(const float c[3], float a) {
    return (ImVec4_c){c[0], c[1], c[2], a};
}

void theme_accent(EpiStyle st, float out[3]) {
    const Palette *p = &PALETTES[(unsigned)st < EPI_STYLE_COUNT ? st : 0];
    out[0] = p->accent[0], out[1] = p->accent[1], out[2] = p->accent[2];
}

void theme_text(EpiStyle st, float out[3]) {
    const Palette *p = &PALETTES[(unsigned)st < EPI_STYLE_COUNT ? st : 0];
    out[0] = p->text[0], out[1] = p->text[1], out[2] = p->text[2];
}

void theme_apply(EpiStyle st) {
    const Palette *p = &PALETTES[(unsigned)st < EPI_STYLE_COUNT ? st : 0];
    ImGuiStyle *s = igGetStyle();
    if (p->light) {
        igStyleColorsLight(s);
    } else {
        igStyleColorsDark(s);
    }
    s->WindowRounding = 12.0f;
    s->ChildRounding = 8.0f;
    s->FrameRounding = 8.0f;
    s->PopupRounding = 10.0f;
    s->GrabRounding = 8.0f;
    s->ScrollbarRounding = 8.0f;
    s->WindowBorderSize = 0.0f;
    s->FrameBorderSize = 0.0f;
    s->PopupBorderSize = 0.0f;
    s->WindowPadding = (ImVec2_c){14.0f, 10.0f};
    s->FramePadding = (ImVec2_c){10.0f, 6.0f};
    s->ItemSpacing = (ImVec2_c){10.0f, 8.0f};
    s->GrabMinSize = 12.0f;

    ImVec4 *c = s->Colors;
    const ImVec4_c accent = v4(p->accent, 1.0f);
    c[ImGuiCol_Text] = v4(p->text, 1.0f);
    c[ImGuiCol_TextDisabled] = v4(p->text_dim, 1.0f);
    c[ImGuiCol_WindowBg] = (ImVec4_c){p->bg[0], p->bg[1], p->bg[2], p->bg[3]};
    c[ImGuiCol_PopupBg] = (ImVec4_c){p->bg[0], p->bg[1], p->bg[2], 0.96f};
    c[ImGuiCol_FrameBg] = (ImVec4_c){p->frame[0], p->frame[1], p->frame[2], p->frame[3]};
    c[ImGuiCol_FrameBgHovered] = (ImVec4_c){p->frame_hover[0], p->frame_hover[1], p->frame_hover[2], p->frame_hover[3]};
    c[ImGuiCol_FrameBgActive] = (ImVec4_c){p->frame_active[0], p->frame_active[1], p->frame_active[2], p->frame_active[3]};
    c[ImGuiCol_Button] = c[ImGuiCol_FrameBg];
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_FrameBgHovered];
    c[ImGuiCol_ButtonActive] = c[ImGuiCol_FrameBgActive];
    c[ImGuiCol_Header] = c[ImGuiCol_FrameBg];
    c[ImGuiCol_HeaderHovered] = c[ImGuiCol_FrameBgHovered];
    c[ImGuiCol_HeaderActive] = c[ImGuiCol_FrameBgActive];
    c[ImGuiCol_SliderGrab] = accent;
    c[ImGuiCol_SliderGrabActive] = v4(p->accent, 0.8f);
    c[ImGuiCol_CheckMark] = accent;
    c[ImGuiCol_TitleBg] = (ImVec4_c){p->bg[0], p->bg[1], p->bg[2], 0.95f};
    c[ImGuiCol_TitleBgActive] = c[ImGuiCol_TitleBg];
    c[ImGuiCol_TitleBgCollapsed] = c[ImGuiCol_TitleBg];
    c[ImGuiCol_Separator] = v4(p->text_dim, 0.35f);
    c[ImGuiCol_Border] = v4(p->text_dim, 0.25f);
}
