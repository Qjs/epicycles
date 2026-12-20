#include "fixtures.h"

#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBIW_ASSERT(x) ((void)(x))
#include "stb_image_write.h"

EpiGray fx_gray_filled_rect(int w, int h, int x0, int y0, int x1, int y1) {
    EpiGray g = {w, h, malloc((size_t)w * (size_t)h * sizeof(float))};
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            g.px[y * w + x] = (x >= x0 && x < x1 && y >= y0 && y < y1) ? 0.0f : 1.0f;
        }
    }
    return g;
}

unsigned char *fx_png_rgba(int w, int h, const unsigned char *rgba, int *out_len) {
    return stbi_write_png_to_mem(rgba, w * 4, w, h, 4, out_len);
}

unsigned char *fx_png_solid(int w, int h, unsigned char r, unsigned char g, unsigned char b, int *out_len) {
    size_t n = (size_t)w * (size_t)h;
    unsigned char *rgba = malloc(n * 4);
    for (size_t i = 0; i < n; ++i) {
        rgba[i * 4 + 0] = r;
        rgba[i * 4 + 1] = g;
        rgba[i * 4 + 2] = b;
        rgba[i * 4 + 3] = 255;
    }
    unsigned char *png = fx_png_rgba(w, h, rgba, out_len);
    free(rgba);
    return png;
}
