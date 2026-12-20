#ifndef EPI_RENDER_BLOOM_H
#define EPI_RENDER_BLOOM_H

#include <stdbool.h>

/* Offscreen "bright layer" + half-resolution separable blur, composited over a background. */
typedef struct Bloom Bloom;

Bloom *bloom_create(void);
void bloom_destroy(Bloom *b);
void bloom_resize(Bloom *b, int w_px, int h_px);
/* Bind the full-res layer (cleared to transparent) as the render target. */
void bloom_begin(Bloom *b);
/* Draw bg, then the layer, then its blur added with `strength` (0 = no glow pass at all)
 * into the default framebuffer. */
void bloom_composite(Bloom *b, const float bg_rgb[3], float strength);

#endif
