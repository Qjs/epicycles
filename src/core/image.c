#include "core/image.h"

#include "stb_image.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void gray_zero(EpiGray *g) {
    g->w = 0;
    g->h = 0;
    g->px = NULL;
}

/* Area-average downscale of a w x h float image to dw x dh. */
static float *box_downscale(const float *src, int w, int h, int dw, int dh) {
    float *dst = malloc((size_t)dw * (size_t)dh * sizeof(float));
    if (!dst) {
        return NULL;
    }
    const double sx = (double)w / dw;
    const double sy = (double)h / dh;
    for (int y = 0; y < dh; ++y) {
        const double y0 = y * sy, y1 = (y + 1) * sy;
        for (int x = 0; x < dw; ++x) {
            const double x0 = x * sx, x1 = (x + 1) * sx;
            double sum = 0.0, area = 0.0;
            for (int iy = (int)y0; iy < h && iy < (int)ceil(y1); ++iy) {
                const double cy = fmin(y1, iy + 1.0) - fmax(y0, (double)iy);
                for (int ix = (int)x0; ix < w && ix < (int)ceil(x1); ++ix) {
                    const double cx = fmin(x1, ix + 1.0) - fmax(x0, (double)ix);
                    const double a = cx * cy;
                    sum += a * src[(size_t)iy * (size_t)w + (size_t)ix];
                    area += a;
                }
            }
            dst[(size_t)y * (size_t)dw + (size_t)x] = area > 0.0 ? (float)(sum / area) : 1.0f;
        }
    }
    return dst;
}

EpiStatus epi_image_from_memory(const unsigned char *bytes, size_t len, int max_side, EpiGray *out) {
    gray_zero(out);
    if (!bytes || len == 0 || len > (size_t)0x7fffffff || max_side < 1) {
        return EPI_ERR_DECODE;
    }
    int w = 0, h = 0, comp = 0;
    unsigned char *rgba = stbi_load_from_memory(bytes, (int)len, &w, &h, &comp, 4);
    if (!rgba || w < 1 || h < 1) {
        stbi_image_free(rgba);
        return EPI_ERR_DECODE;
    }
    const size_t n = (size_t)w * (size_t)h;
    float *full = malloc(n * sizeof(float));
    if (!full) {
        stbi_image_free(rgba);
        return EPI_ERR_MEMORY;
    }
    for (size_t i = 0; i < n; ++i) {
        const float a = rgba[i * 4 + 3] / 255.0f;
        const float luma = (0.299f * rgba[i * 4 + 0] + 0.587f * rgba[i * 4 + 1] + 0.114f * rgba[i * 4 + 2]) / 255.0f;
        full[i] = a * luma + (1.0f - a); /* flatten onto white */
    }
    stbi_image_free(rgba);

    const int long_side = w > h ? w : h;
    if (long_side <= max_side) {
        out->w = w;
        out->h = h;
        out->px = full;
        return EPI_OK;
    }
    const double scale = (double)max_side / long_side;
    int dw = (int)lround(w * scale);
    int dh = (int)lround(h * scale);
    dw = dw < 1 ? 1 : (dw > max_side ? max_side : dw);
    dh = dh < 1 ? 1 : (dh > max_side ? max_side : dh);
    float *small = box_downscale(full, w, h, dw, dh);
    free(full);
    if (!small) {
        return EPI_ERR_MEMORY;
    }
    out->w = dw;
    out->h = dh;
    out->px = small;
    return EPI_OK;
}

EpiStatus epi_image_load_file(const char *path, int max_side, EpiGray *out) {
    gray_zero(out);
    FILE *f = path ? fopen(path, "rb") : NULL;
    if (!f) {
        return EPI_ERR_DECODE;
    }
    unsigned char *buf = NULL;
    size_t len = 0, cap = 0;
    for (;;) {
        if (len == cap) {
            cap = cap ? cap * 2 : 1u << 16;
            unsigned char *nb = realloc(buf, cap);
            if (!nb) {
                free(buf);
                fclose(f);
                return EPI_ERR_MEMORY;
            }
            buf = nb;
        }
        const size_t got = fread(buf + len, 1, cap - len, f);
        len += got;
        if (got == 0) {
            break;
        }
    }
    fclose(f);
    EpiStatus st = epi_image_from_memory(buf, len, max_side, out);
    free(buf);
    return st;
}

void epi_gray_free(EpiGray *g) {
    if (g) {
        free(g->px);
        gray_zero(g);
    }
}
