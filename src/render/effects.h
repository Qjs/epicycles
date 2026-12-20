#ifndef EPI_RENDER_EFFECTS_H
#define EPI_RENDER_EFFECTS_H

#include "core/types.h"
#include "render/batch.h"

#include <stdbool.h>

/* The pen-effect hook: particle effects (sparkles, fire, ...) attach here later.
 * v1 registers only "None". To add one: implement a PenEffect and append it to the
 * registry in effects.c; the scene never needs to change. */

typedef struct PenState {
    float x, y;       /* pen position, scene units */
    float vx, vy;     /* pen velocity, scene units per second */
    float t;          /* loop phase in [0, 1) */
    bool pen_down;    /* false inside a pen-up range */
    float r, g, b, a; /* current trail colour (style-dependent) */
} PenState;

typedef struct EffectDrawContext {
    float view[4];        /* scene -> clip transform, as batch_begin takes it */
    EpiStyle style;
    SpriteBatch *sprites; /* already begun with additive (glow styles) or alpha (Ink) blending */
} EffectDrawContext;

typedef struct PenEffect {
    const char *name; /* shown in UI later */
    void *(*create)(void);
    void (*destroy)(void *self);
    void (*reset)(void *self); /* new drawing / trail cleared */
    void (*update)(void *self, const PenState *pen, float dt);
    void (*draw)(void *self, const EffectDrawContext *ctx);
} PenEffect;

int effects_count(void);
const PenEffect *effects_get(int i); /* index 0 = "None"; NULL if out of range */

#endif
