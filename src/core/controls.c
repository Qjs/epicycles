#include "core/controls.h"

#include <math.h>

const int EPI_CIRCLE_PRESETS[EPI_CIRCLE_PRESET_COUNT] = {8, 16, 32, 64, 128, 256, 512, 1024};

int epi_circles_from_slider(float u) {
    const float c = u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u);
    const long n = lroundf(exp2f(10.0f * c));
    return n < 1 ? 1 : (n > EPI_CIRCLES_MAX ? EPI_CIRCLES_MAX : (int)n);
}

float epi_slider_from_circles(int n) {
    if (n < 1) {
        n = 1;
    }
    return log2f((float)n) / 10.0f;
}

int epi_circles_clamp(int requested, int available) {
    const int n = requested < available ? requested : available;
    return n < 0 ? 0 : n;
}

float epi_phase_advance(float t, float dt, float loop_seconds, float speed) {
    if (!(loop_seconds > 0.0f)) {
        return t;
    }
    float r = fmodf(t + dt * speed / loop_seconds, 1.0f);
    if (r < 0.0f) {
        r += 1.0f;
    }
    return r >= 1.0f ? 0.0f : r;
}

unsigned epi_load_next(EpiLoadGen *g) {
    return ++g->gen;
}

bool epi_load_current(const EpiLoadGen *g, unsigned id) {
    return g->gen == id;
}
