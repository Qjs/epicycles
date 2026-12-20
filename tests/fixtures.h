#ifndef EPI_TEST_FIXTURES_H
#define EPI_TEST_FIXTURES_H

#include "core/types.h"

/* White background, black filled rect [x0,x1) x [y0,y1). Caller frees with epi_gray_free. */
EpiGray fx_gray_filled_rect(int w, int h, int x0, int y0, int x1, int y1);
/* Encode RGBA pixels as PNG. Caller frees with free(). */
unsigned char *fx_png_rgba(int w, int h, const unsigned char *rgba, int *out_len);
/* PNG of a solid colour. Caller frees with free(). */
unsigned char *fx_png_solid(int w, int h, unsigned char r, unsigned char g, unsigned char b, int *out_len);

#endif
