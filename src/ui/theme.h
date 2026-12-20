#ifndef EPI_UI_THEME_H
#define EPI_UI_THEME_H

#include "core/types.h"

/* Restyle ImGui to match a drawing style: translucent bar, rounded frames, accent colours. */
void theme_apply(EpiStyle st);
/* Accent colour of the style, RGB 0..1 (used for the title and prompt). */
void theme_accent(EpiStyle st, float out[3]);
/* Main text colour of the style, RGB 0..1. */
void theme_text(EpiStyle st, float out[3]);

#endif
