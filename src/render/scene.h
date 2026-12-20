#ifndef EPI_RENDER_SCENE_H
#define EPI_RENDER_SCENE_H

#include "core/drawing.h"
#include "core/types.h"

typedef struct Scene Scene;

Scene *scene_create(void);
void scene_destroy(Scene *s);
/* Framebuffer size in pixels and pixels per logical point (HiDPI). */
void scene_resize(Scene *s, int w_px, int h_px, float density);
void scene_set_drawing(Scene *s, const EpiDrawing *d); /* borrows d; resets t, clears trail, resets effect */
void scene_set_circles(Scene *s, int n);               /* clamped to the drawing; clears trail */
void scene_set_style(Scene *s, EpiStyle st);
void scene_set_drop_glow(Scene *s, float amount);      /* 0..1 animated border */
void scene_clear_trail(Scene *s);
void scene_update(Scene *s, float dt, float speed, bool playing); /* loop is EPI_LOOP_SECONDS at speed 1 */
void scene_render(Scene *s);
int scene_circles(const Scene *s);
/* Free-draw sketch in window pixels (y down), borrowed. While active only the sketch is drawn
 * (an empty canvas when n == 0); inactive shows the drawing again. */
void scene_set_sketch(Scene *s, bool active, const EpiVec2 *pts_px, int n);                     /* circles actually shown */

#endif
