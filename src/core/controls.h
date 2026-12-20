#ifndef EPI_CORE_CONTROLS_H
#define EPI_CORE_CONTROLS_H

#define EPI_CIRCLE_PRESET_COUNT 8
extern const int EPI_CIRCLE_PRESETS[EPI_CIRCLE_PRESET_COUNT]; /* 8 .. 1024 */
#define EPI_CIRCLES_DEFAULT 128
#define EPI_CIRCLES_MAX 1024
#define EPI_LOOP_SECONDS 10.0f

int epi_circles_from_slider(float u);          /* u in [0,1] -> round(2^(10u)), clamped 1..1024 */
float epi_slider_from_circles(int n);          /* log2(n) / 10 */
int epi_circles_clamp(int requested, int available); /* min(requested, available), >= 0 */
float epi_phase_advance(float t, float dt, float loop_seconds, float speed); /* wraps to [0,1) */

#include <stdbool.h>
/* Generation counter: a slow load (a download) only lands if nothing newer started since. */
typedef struct { unsigned gen; } EpiLoadGen;
unsigned epi_load_next(EpiLoadGen *g);
bool epi_load_current(const EpiLoadGen *g, unsigned id);

#endif
