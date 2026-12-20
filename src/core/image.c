#include "core/image.h"

#include "stb_image.h"

#include <ctype.h>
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
    /* Flatten transparency onto a background that contrasts with the visible pixels: white for
     * dark shapes, black for light ones (a white logo on alpha 0 must not vanish). */
    double vis_luma = 0.0, vis_alpha = 0.0;
    for (size_t i = 0; i < n; ++i) {
        full[i] = (0.299f * rgba[i * 4 + 0] + 0.587f * rgba[i * 4 + 1] + 0.114f * rgba[i * 4 + 2]) / 255.0f;
        const float a = rgba[i * 4 + 3] / 255.0f;
        vis_luma += a * full[i];
        vis_alpha += a;
    }
    const float bg = (vis_alpha > 0.0 && vis_luma / vis_alpha > 0.5) ? 0.0f : 1.0f;
    for (size_t i = 0; i < n; ++i) {
        const float a = rgba[i * 4 + 3] / 255.0f;
        full[i] = a * full[i] + (1.0f - a) * bg;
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

EpiStatus epi_image_load_file_limit(const char *path, int max_side, size_t max_bytes, EpiGray *out) {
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
        if (len > max_bytes) { /* too big to be worth decoding: stop reading */
            free(buf);
            fclose(f);
            return EPI_ERR_DECODE;
        }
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

EpiStatus epi_image_load_file(const char *path, int max_side, EpiGray *out) {
    return epi_image_load_file_limit(path, max_side, EPI_MAX_FETCH_BYTES, out);
}

bool epi_drop_path_is_temp(const char *path) {
    static const char prefix[] = "/tmp/filedrop/";
    return path && strncmp(path, prefix, sizeof prefix - 1) == 0 && path[sizeof prefix - 1] != '\0' &&
           !strstr(path, "..");
}

static bool has_prefix_nocase(const char *s, const char *prefix) {
    for (; *prefix; ++s, ++prefix) {
        if (tolower((unsigned char)*s) != *prefix) {
            return false;
        }
    }
    return true;
}

bool epi_url_is_fetchable(const char *s) {
    if (!s) {
        return false;
    }
    while (isspace((unsigned char)*s)) {
        ++s;
    }
    if (!has_prefix_nocase(s, "http://") && !has_prefix_nocase(s, "https://") && !has_prefix_nocase(s, "data:image/")) {
        return false;
    }
    /* One URL only: whitespace is allowed only as trailing padding. */
    const char *ws = s;
    while (*ws && !isspace((unsigned char)*ws)) {
        ++ws;
    }
    while (isspace((unsigned char)*ws)) {
        ++ws;
    }
    return *ws == '\0';
}

bool epi_fetch_size_ok(size_t n) {
    return n > 0 && n <= EPI_MAX_FETCH_BYTES;
}

bool epi_fetch_too_big(unsigned long long total, unsigned long long received) {
    return total > EPI_MAX_FETCH_BYTES || received > EPI_MAX_FETCH_BYTES;
}

const char *epi_load_error_message(EpiStatus st, bool from_url) {
    if (st == EPI_ERR_NO_EDGES) {
        return "No edges found, try more Detail";
    }
    return from_url ? EPI_MSG_BLOCKED_DRAG : "Couldn't read that image";
}
