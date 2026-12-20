#include "render/effects.h"

#include <stddef.h>

static void *none_create(void) {
    static int token;
    return &token;
}
static void none_destroy(void *self) { (void)self; }
static void none_reset(void *self) { (void)self; }
static void none_update(void *self, const PenState *pen, float dt) {
    (void)self, (void)pen, (void)dt;
}
static void none_draw(void *self, const EffectDrawContext *ctx) {
    (void)self, (void)ctx;
}

static const PenEffect REGISTRY[] = {
    {"None", none_create, none_destroy, none_reset, none_update, none_draw},
};

int effects_count(void) {
    return (int)(sizeof REGISTRY / sizeof REGISTRY[0]);
}

const PenEffect *effects_get(int i) {
    return (i >= 0 && i < effects_count()) ? &REGISTRY[i] : NULL;
}
