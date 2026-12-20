#include "core/edges.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

float epi_detail_threshold(float detail) {
    const float d = detail < 0.0f ? 0.0f : (detail > 1.0f ? 1.0f : detail);
    return 0.35f * expf(-2.5f * d);
}

int epi_detail_min_chain(float detail) {
    const float d = detail < 0.0f ? 0.0f : (detail > 1.0f ? 1.0f : detail);
    const int n = (int)lroundf(40.0f - 36.0f * d);
    return n < 2 ? 2 : n;
}

long epi_detail_point_budget(float detail) {
    const float d = detail < 0.0f ? 0.0f : (detail > 1.0f ? 1.0f : detail);
    return lroundf(800.0f * expf(2.64f * d)); /* 800 at 0, ~3000 at 0.5, ~11000 at 1 */
}

static inline int clampi(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

/* Separable 5-tap Gaussian, sigma ~1.2, clamped borders. */
static void blur5(const float *src, float *tmp, float *dst, int w, int h) {
    static const float k[5] = {0.0702f, 0.2315f, 0.3966f, 0.2315f, 0.0702f};
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float s = 0.0f;
            for (int i = -2; i <= 2; ++i) {
                s += k[i + 2] * src[y * w + clampi(x + i, 0, w - 1)];
            }
            tmp[y * w + x] = s;
        }
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float s = 0.0f;
            for (int i = -2; i <= 2; ++i) {
                s += k[i + 2] * tmp[clampi(y + i, 0, h - 1) * w + x];
            }
            dst[y * w + x] = s;
        }
    }
}

EpiStatus epi_edges_detect(const EpiGray *g, float detail, EpiEdgeMap *out) {
    out->w = 0;
    out->h = 0;
    out->on = NULL;
    if (!g || !g->px || g->w < 1 || g->h < 1) {
        return EPI_ERR_NO_EDGES;
    }
    const int w = g->w, h = g->h;
    const size_t n = (size_t)w * (size_t)h;
    float *blur = malloc(n * sizeof(float));
    float *tmp = malloc(n * sizeof(float));
    float *mag = malloc(n * sizeof(float));
    unsigned char *dir = malloc(n);
    unsigned char *on = calloc(n, 1);
    if (!blur || !tmp || !mag || !dir || !on) {
        free(blur), free(tmp), free(mag), free(dir), free(on);
        return EPI_ERR_MEMORY;
    }
    blur5(g->px, tmp, blur, w, h);

    float max_mag = 0.0f;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int xm = clampi(x - 1, 0, w - 1), xp = clampi(x + 1, 0, w - 1);
            const int ym = clampi(y - 1, 0, h - 1), yp = clampi(y + 1, 0, h - 1);
#define P(xx, yy) blur[(yy) * w + (xx)]
            const float gx = (P(xp, ym) + 2.0f * P(xp, y) + P(xp, yp)) - (P(xm, ym) + 2.0f * P(xm, y) + P(xm, yp));
            const float gy = (P(xm, yp) + 2.0f * P(x, yp) + P(xp, yp)) - (P(xm, ym) + 2.0f * P(x, ym) + P(xp, ym));
#undef P
            const float m = sqrtf(gx * gx + gy * gy);
            mag[y * w + x] = m;
            if (m > max_mag) {
                max_mag = m;
            }
            /* Quantize gradient direction: 0 = horizontal, 1 = 45deg, 2 = vertical, 3 = 135deg. */
            float a = atan2f(gy, gx);
            if (a < 0.0f) {
                a += 3.14159265f;
            }
            dir[y * w + x] = (unsigned char)((int)lroundf(a / (3.14159265f / 4.0f)) % 4);
        }
    }

    int count = 0;
    if (max_mag > 1e-4f) {
        const float thr = epi_detail_threshold(detail) * max_mag;
        static const int ox[4] = {1, 1, 0, -1};
        static const int oy[4] = {0, 1, 1, 1};
        for (int y = 1; y < h - 1; ++y) {
            for (int x = 1; x < w - 1; ++x) {
                const float m = mag[y * w + x];
                if (m < thr) {
                    continue;
                }
                const int d = dir[y * w + x];
                const float a = mag[(y - oy[d]) * w + (x - ox[d])];
                const float b = mag[(y + oy[d]) * w + (x + ox[d])];
                /* Asymmetric tie-break keeps exactly one pixel across a symmetric ridge. */
                if (m > a && m >= b) {
                    on[y * w + x] = 1;
                    ++count;
                }
            }
        }
    }
    free(blur), free(tmp), free(mag), free(dir);
    out->w = w;
    out->h = h;
    out->on = on;
    return count > 0 ? EPI_OK : EPI_ERR_NO_EDGES;
}

void epi_edges_free(EpiEdgeMap *e) {
    if (e) {
        free(e->on);
        e->on = NULL;
        e->w = e->h = 0;
    }
}
