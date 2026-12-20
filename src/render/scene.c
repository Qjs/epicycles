#include "render/scene.h"

#include "core/controls.h"
#include "core/fourier.h"
#include "render/batch.h"
#include "render/bloom.h"
#include "render/effects.h"
#include "render/gl.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define TAU 6.2831853f

typedef struct {
    float bg[3];
    float ring[4];
    float arm[4];
    float pen[4];
    float pen_size;     /* logical px */
    float trail_width;  /* logical px */
    float penup_alpha;  /* 0 = hidden */
    float glow;         /* bloom strength, 0 = none */
    bool additive;
    float border[3];
} StyleDef;

static const StyleDef STYLES[EPI_STYLE_COUNT] = {
    [EPI_STYLE_NEON] = {{0.02f, 0.02f, 0.045f}, {0.55f, 0.40f, 1.0f, 0.16f}, {0.75f, 0.70f, 1.0f, 0.35f},
                        {1.0f, 0.97f, 0.95f, 1.0f}, 16.0f, 2.2f, 0.10f, 1.6f, true, {0.2f, 0.9f, 1.0f}},
    [EPI_STYLE_RAINBOW] = {{0.025f, 0.02f, 0.035f}, {1.0f, 1.0f, 1.0f, 0.10f}, {1.0f, 1.0f, 1.0f, 0.28f},
                           {1.0f, 1.0f, 1.0f, 1.0f}, 14.0f, 2.4f, 0.10f, 1.3f, true, {1.0f, 0.5f, 0.9f}},
    [EPI_STYLE_INK] = {{0.957f, 0.945f, 0.918f}, {0.45f, 0.45f, 0.48f, 0.22f}, {0.25f, 0.25f, 0.30f, 0.50f},
                       {0.08f, 0.08f, 0.10f, 1.0f}, 7.0f, 2.0f, 0.0f, 0.0f, false, {0.1f, 0.1f, 0.12f}},
};

struct Scene {
    const EpiDrawing *drawing;
    int n;
    EpiStyle style;
    float t, drawn, clock, drop_glow;
    EpiVec2 *curve;            /* EPI_SAMPLES points of the n-circle curve */
    unsigned char *curve_down; /* per sample: pen down? */
    bool curve_valid;
    EpiVec2 *centers;
    int centers_cap;
    EpiVec2 pen, prev_pen;
    SpriteBatch *batch;
    Bloom *bloom;
    const PenEffect *effect;
    void *effect_self;
    PenState pen_state;
    int w, h;
    float density;
    const EpiVec2 *sketch;
    int sketch_n;
    bool sketch_active;
};

Scene *scene_create(void) {
    Scene *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->curve = malloc(EPI_SAMPLES * sizeof(EpiVec2));
    s->curve_down = malloc(EPI_SAMPLES);
    s->batch = batch_create();
    s->bloom = bloom_create();
    s->effect = effects_get(0);
    s->effect_self = s->effect->create();
    s->density = 1.0f;
    s->n = EPI_CIRCLES_DEFAULT;
    if (!s->curve || !s->curve_down || !s->batch || !s->bloom) {
        scene_destroy(s);
        return NULL;
    }
    return s;
}

void scene_destroy(Scene *s) {
    if (!s) return;
    if (s->effect) s->effect->destroy(s->effect_self);
    batch_destroy(s->batch);
    bloom_destroy(s->bloom);
    free(s->curve);
    free(s->curve_down);
    free(s->centers);
    free(s);
}

void scene_resize(Scene *s, int w_px, int h_px, float density) {
    s->w = w_px > 0 ? w_px : 1;
    s->h = h_px > 0 ? h_px : 1;
    s->density = density > 0.0f ? density : 1.0f;
    bloom_resize(s->bloom, s->w, s->h);
    batch_set_viewport(s->batch, s->w, s->h);
}

void scene_clear_trail(Scene *s) {
    s->drawn = 0.0f;
    if (s->effect) s->effect->reset(s->effect_self);
}

int scene_circles(const Scene *s) {
    return s->drawing ? epi_circles_clamp(s->n, s->drawing->circle_count) : 0;
}

/* The n-circle curve at EPI_SAMPLES points is an inverse FFT of the kept coefficients. */
static void rebuild_curve(Scene *s) {
    s->curve_valid = false;
    if (!s->drawing) return;
    const int n = scene_circles(s);
    float *re = calloc(EPI_SAMPLES, sizeof(float));
    float *im = calloc(EPI_SAMPLES, sizeof(float));
    if (!re || !im) {
        free(re), free(im);
        return;
    }
    for (int i = 0; i < n; ++i) {
        const EpiCircle *c = &s->drawing->circles[i];
        const int bin = ((int)c->k % EPI_SAMPLES + EPI_SAMPLES) % EPI_SAMPLES;
        re[bin] += c->radius * cosf(c->phase) * (float)EPI_SAMPLES;
        im[bin] += c->radius * sinf(c->phase) * (float)EPI_SAMPLES;
    }
    epi_fft(re, im, EPI_SAMPLES, true);
    for (int j = 0; j < EPI_SAMPLES; ++j) {
        s->curve[j] = (EpiVec2){re[j], im[j]};
        s->curve_down[j] = epi_drawing_pen_down(s->drawing, ((float)j + 0.5f) / EPI_SAMPLES) ? 1 : 0;
    }
    free(re);
    free(im);
    if (s->centers_cap < n + 1) {
        EpiVec2 *nc = realloc(s->centers, (size_t)(n + 1) * sizeof(EpiVec2));
        if (!nc) return;
        s->centers = nc;
        s->centers_cap = n + 1;
    }
    s->curve_valid = true;
}

void scene_set_drawing(Scene *s, const EpiDrawing *d) {
    s->drawing = d;
    s->t = 0.0f;
    scene_clear_trail(s);
    rebuild_curve(s);
}

void scene_set_circles(Scene *s, int n) {
    s->n = n < 1 ? 1 : n;
    scene_clear_trail(s);
    rebuild_curve(s);
}

void scene_set_style(Scene *s, EpiStyle st) {
    if ((unsigned)st < EPI_STYLE_COUNT) s->style = st;
}

void scene_set_drop_glow(Scene *s, float amount) {
    s->drop_glow = amount < 0.0f ? 0.0f : (amount > 1.0f ? 1.0f : amount);
}

static void hsv(float h, float sat, float v, float out[3]) {
    const float k[3] = {5.0f, 3.0f, 1.0f};
    for (int i = 0; i < 3; ++i) {
        const float x = fmodf(k[i] + h * 6.0f, 6.0f);
        const float m = fmaxf(0.0f, fminf(fminf(x, 4.0f - x), 1.0f));
        out[i] = v - v * sat * m;
    }
}

static void trail_color(EpiStyle st, float t, float out[3]) {
    switch (st) {
    case EPI_STYLE_RAINBOW:
        hsv(t, 0.85f, 1.0f, out);
        break;
    case EPI_STYLE_INK:
        out[0] = 0.08f, out[1] = 0.08f, out[2] = 0.10f;
        break;
    default: {
        const float m = 0.5f - 0.5f * cosf(TAU * t); /* cyan -> magenta -> cyan */
        out[0] = 0.15f + 0.85f * m;
        out[1] = 0.90f - 0.65f * m;
        out[2] = 1.00f - 0.15f * m;
        break;
    }
    }
}

void scene_update(Scene *s, float dt, float speed, bool playing) {
    s->clock += dt;
    if (!s->drawing || !s->curve_valid) return;
    if (playing) {
        s->t = epi_phase_advance(s->t, dt, EPI_LOOP_SECONDS, speed);
        s->drawn = fminf(1.0f, s->drawn + dt * speed / EPI_LOOP_SECONDS);
    }
    s->prev_pen = s->pen;
    s->pen = epi_fourier_eval(s->drawing->circles, scene_circles(s), s->t, s->centers);
    float col[3];
    trail_color(s->style, s->t, col);
    const float inv = dt > 1e-5f ? 1.0f / dt : 0.0f;
    s->pen_state = (PenState){s->pen.x,
                              s->pen.y,
                              (s->pen.x - s->prev_pen.x) * inv,
                              (s->pen.y - s->prev_pen.y) * inv,
                              s->t,
                              epi_drawing_pen_down(s->drawing, s->t),
                              col[0],
                              col[1],
                              col[2],
                              1.0f};
    s->effect->update(s->effect_self, &s->pen_state, dt);
}

static void scene_view(const Scene *s, float view[4]) {
    const float margin = 0.10f;
    const float px_per_unit = 0.5f * (1.0f - 2.0f * margin) * (float)(s->w < s->h ? s->w : s->h);
    view[0] = px_per_unit * 2.0f / (float)s->w;
    view[1] = px_per_unit * 2.0f / (float)s->h;
    view[2] = 0.0f;
    view[3] = -0.03f; /* nudge down a little: the top bar lives above */
}

static void draw_trail(Scene *s, const StyleDef *sd) {
    if (s->drawn <= 0.0f) return;
    const float head = s->t * EPI_SAMPLES;
    const int len = (int)(s->drawn * EPI_SAMPLES);
    const int head_i = (int)floorf(head);
    const float base_w = sd->trail_width * s->density;
    float rgba[4];
    for (int back = len; back >= 1; --back) {
        const int i0 = ((head_i - back) % EPI_SAMPLES + EPI_SAMPLES) % EPI_SAMPLES;
        const int i1 = (i0 + 1) % EPI_SAMPLES;
        const float age = (float)back / EPI_SAMPLES;
        float b = 1.0f - 0.7f * age * age;
        if (!s->curve_down[i0]) {
            if (sd->penup_alpha <= 0.0f) continue;
            b *= sd->penup_alpha;
        }
        trail_color(s->style, (float)i0 / EPI_SAMPLES, rgba);
        rgba[3] = b;
        float w = base_w;
        if (s->style == EPI_STYLE_INK) {
            w *= 0.8f + 0.25f * sinf((float)i0 * 0.031f) + 0.1f * sinf((float)i0 * 0.17f);
        }
        batch_line(s->batch, s->curve[i0], s->curve[i1], w, rgba);
    }
    /* Last bit from the newest sample to the live pen. */
    const int last = ((head_i % EPI_SAMPLES) + EPI_SAMPLES) % EPI_SAMPLES;
    if (s->curve_down[last] || sd->penup_alpha > 0.0f) {
        trail_color(s->style, s->t, rgba);
        rgba[3] = s->curve_down[last] ? 1.0f : sd->penup_alpha;
        batch_line(s->batch, s->curve[last], s->pen, base_w, rgba);
    }
}

static void draw_arms(Scene *s, const StyleDef *sd) {
    const int n = scene_circles(s);
    const float ring_w = 1.0f * s->density, arm_w = 1.3f * s->density;
    for (int i = 0; i < n; ++i) {
        const float fade = 1.0f / (1.0f + 0.02f * (float)i); /* small, fast circles recede */
        const float ring[4] = {sd->ring[0], sd->ring[1], sd->ring[2], sd->ring[3] * fade};
        const float arm[4] = {sd->arm[0], sd->arm[1], sd->arm[2], sd->arm[3] * (0.4f + 0.6f * fade)};
        const EpiCircle *c = &s->drawing->circles[i];
        if (c->k != 0) {
            batch_ring(s->batch, s->centers[i], c->radius, ring_w, ring);
        }
        batch_line(s->batch, s->centers[i], s->centers[i + 1], arm_w, arm);
    }
}

static void draw_pen(Scene *s, const StyleDef *sd) {
    const float d = s->density;
    if (sd->additive) {
        float halo[4];
        trail_color(s->style, s->t, halo);
        halo[3] = 0.9f;
        batch_sprite(s->batch, s->pen, sd->pen_size * 2.2f * d, halo);
        batch_sprite(s->batch, s->pen, sd->pen_size * d, sd->pen);
    } else {
        batch_sprite(s->batch, s->pen, sd->pen_size * d, sd->pen);
    }
}

static void draw_drop_border(Scene *s, const StyleDef *sd) {
    if (s->drop_glow <= 0.001f) return;
    const float view[4] = {2.0f / (float)s->w, 2.0f / (float)s->h, -1.0f, -1.0f};
    batch_begin(s->batch, view, sd->additive ? EPI_BLEND_ADD : EPI_BLEND_ALPHA);
    const float inset = 14.0f * s->density, w = (float)s->w, h = (float)s->h;
    const float pulse = 0.65f + 0.35f * sinf(s->clock * 5.0f);
    const float col[4] = {sd->border[0], sd->border[1], sd->border[2], s->drop_glow * pulse};
    const EpiVec2 c[4] = {{inset, inset}, {w - inset, inset}, {w - inset, h - inset}, {inset, h - inset}};
    for (int i = 0; i < 4; ++i) {
        batch_line(s->batch, c[i], c[(i + 1) % 4], 5.0f * s->density, col);
    }
    batch_end(s->batch);
}

void scene_set_sketch(Scene *s, bool active, const EpiVec2 *pts_px, int n) {
    s->sketch_active = active;
    s->sketch = pts_px;
    s->sketch_n = (active && pts_px) ? n : 0;
}

static void draw_sketch(Scene *s, const StyleDef *sd) {
    const float view[4] = {2.0f / (float)s->w, -2.0f / (float)s->h, -1.0f, 1.0f}; /* pixels, y down */
    batch_begin(s->batch, view, EPI_BLEND_MAX);
    float rgba[4];
    const float w = sd->trail_width * s->density;
    for (int i = 1; i < s->sketch_n; ++i) {
        /* Colour runs along the stroke the same way it will along the finished trail. */
        trail_color(s->style, (float)i / (float)s->sketch_n, rgba);
        rgba[3] = 1.0f;
        batch_line(s->batch, s->sketch[i - 1], s->sketch[i], w, rgba);
    }
    batch_end(s->batch);
    if (s->sketch_n > 0) {
        batch_begin(s->batch, view, sd->additive ? EPI_BLEND_ADD : EPI_BLEND_ALPHA);
        batch_sprite(s->batch, s->sketch[s->sketch_n - 1], sd->pen_size * s->density, sd->pen);
        batch_end(s->batch);
    }
}

void scene_render(Scene *s) {
    const StyleDef *sd = &STYLES[s->style];
    bloom_begin(s->bloom);
    if (s->sketch_active) {
        draw_sketch(s, sd);
    } else if (s->drawing && s->curve_valid) {
        float view[4];
        scene_view(s, view);
        const EpiBlend blend = sd->additive ? EPI_BLEND_ADD : EPI_BLEND_ALPHA;
        batch_begin(s->batch, view, EPI_BLEND_MAX);
        draw_trail(s, sd);
        batch_end(s->batch);
        batch_begin(s->batch, view, blend);
        draw_arms(s, sd);
        draw_pen(s, sd);
        batch_end(s->batch);
        /* Effects draw into the bright layer so they glow in Neon and Rainbow. */
        batch_begin(s->batch, view, blend);
        const EffectDrawContext ctx = {{view[0], view[1], view[2], view[3]}, s->style, s->batch};
        s->effect->draw(s->effect_self, &ctx);
        batch_end(s->batch);
    }
    draw_drop_border(s, sd);
    bloom_composite(s->bloom, sd->bg, sd->glow);
}
