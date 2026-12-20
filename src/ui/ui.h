#ifndef EPI_UI_UI_H
#define EPI_UI_UI_H

#include "core/types.h"

#include <SDL3/SDL.h>

typedef struct UiState {
    EpiStyle style;
    int circles;      /* requested count */
    int circles_max;  /* EPI_CIRCLES_MAX, or the link's count */
    float detail;     /* 0..1 */
    bool detail_enabled;
    float speed;      /* loop speed multiplier */
    bool playing;
    bool show_ui;
    bool show_help;
    bool busy;        /* "Tracing..." */
    float drop_hover; /* 0..1 */
    bool show_prompt; /* true while the demo is showing */
    bool link_mode;   /* drawing came from a link: higher presets are disabled */
    bool drawing_mode; /* free draw: waiting for / recording one stroke */
    bool sketching;    /* a stroke is in progress (hides the hint) */
    bool touch;        /* phone or tablet: prompt talks about tapping, not dropping */
} UiState;

typedef struct UiActions {
    bool style_changed, circles_changed, detail_released, copy_link, draw_pressed, open_pressed;
} UiActions;

bool ui_init(SDL_Window *w, SDL_GLContext ctx);
void ui_shutdown(void);
bool ui_process_event(const SDL_Event *e); /* true if ImGui wants the input */
bool ui_wants_keyboard(void);
UiActions ui_frame(UiState *st);           /* builds the bar, panels, prompt, toasts */
void ui_render(void);
void ui_toast(const char *msg);            /* fades after ~3 s */

#endif
