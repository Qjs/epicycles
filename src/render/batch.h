#ifndef EPI_RENDER_BATCH_H
#define EPI_RENDER_BATCH_H

#include "core/types.h"

/* Thick anti-aliased lines, rings and soft sprites, drawn as quads (WebGL ignores glLineWidth).
 * Colours are straight RGBA; the shader outputs premultiplied alpha. */
typedef struct SpriteBatch SpriteBatch;
/* MAX keeps the brightest fragment: dense polylines do not stack into white. */
typedef enum { EPI_BLEND_ALPHA, EPI_BLEND_ADD, EPI_BLEND_MAX } EpiBlend;

SpriteBatch *batch_create(void);
void batch_destroy(SpriteBatch *b);
/* Size of the target in pixels; widths are in these pixels. */
void batch_set_viewport(SpriteBatch *b, int w_px, int h_px);
/* view: clip = p * (view[0], view[1]) + (view[2], view[3]). */
void batch_begin(SpriteBatch *b, const float view[4], EpiBlend blend);
void batch_line(SpriteBatch *b, EpiVec2 a, EpiVec2 c, float width_px, const float rgba[4]);
void batch_ring(SpriteBatch *b, EpiVec2 centre, float radius, float width_px, const float rgba[4]);
void batch_sprite(SpriteBatch *b, EpiVec2 p, float size_px, const float rgba[4]); /* soft round dot */
void batch_end(SpriteBatch *b);

#endif
