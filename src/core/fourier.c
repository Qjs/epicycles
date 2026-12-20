#include "core/fourier.h"

#include <math.h>
#include <stdlib.h>

#define EPI_PI 3.14159265358979323846

void epi_fft(float *re, float *im, int n, bool inverse) {
    /* Bit-reversal permutation. */
    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            float t = re[i];
            re[i] = re[j], re[j] = t;
            t = im[i];
            im[i] = im[j], im[j] = t;
        }
    }
    for (int len = 2; len <= n; len <<= 1) {
        const double ang = (inverse ? 2.0 : -2.0) * EPI_PI / len;
        for (int i = 0; i < n; i += len) {
            for (int k = 0; k < len / 2; ++k) {
                const double wr = cos(ang * k), wi = sin(ang * k);
                const int a = i + k, b = i + k + len / 2;
                const double xr = re[b] * wr - im[b] * wi;
                const double xi = re[b] * wi + im[b] * wr;
                re[b] = (float)(re[a] - xr);
                im[b] = (float)(im[a] - xi);
                re[a] = (float)(re[a] + xr);
                im[a] = (float)(im[a] + xi);
            }
        }
    }
    if (inverse) {
        const float s = 1.0f / (float)n;
        for (int i = 0; i < n; ++i) {
            re[i] *= s;
            im[i] *= s;
        }
    }
}

static int cmp_circle(const void *pa, const void *pb) {
    const EpiCircle *a = pa, *b = pb;
    if (a->radius != b->radius) {
        return a->radius < b->radius ? 1 : -1;
    }
    const int ka = abs(a->k), kb = abs(b->k);
    if (ka != kb) {
        return ka - kb;
    }
    return a->k - b->k;
}

EpiStatus epi_fourier_circles(const EpiVec2 *samples, int S, EpiCircle *out) {
    if (!samples || !out || S < 1 || (S & (S - 1)) != 0 || S > 65536) {
        return EPI_ERR_NO_EDGES;
    }
    float *re = malloc((size_t)S * sizeof(float));
    float *im = malloc((size_t)S * sizeof(float));
    if (!re || !im) {
        free(re), free(im);
        return EPI_ERR_MEMORY;
    }
    for (int j = 0; j < S; ++j) {
        re[j] = samples[j].x;
        im[j] = samples[j].y;
    }
    epi_fft(re, im, S, false);
    for (int b = 0; b < S; ++b) {
        const float cr = re[b] / (float)S, ci = im[b] / (float)S;
        out[b].k = (short)(b < S / 2 ? b : b - S);
        out[b].radius = hypotf(cr, ci);
        out[b].phase = atan2f(ci, cr);
    }
    free(re);
    free(im);
    qsort(out, (size_t)S, sizeof(EpiCircle), cmp_circle);
    return EPI_OK;
}

EpiVec2 epi_fourier_eval(const EpiCircle *c, int n, float t, EpiVec2 *centers) {
    double x = 0.0, y = 0.0;
    if (centers) {
        centers[0] = (EpiVec2){0.0f, 0.0f};
    }
    for (int i = 0; i < n; ++i) {
        const double a = 2.0 * EPI_PI * c[i].k * (double)t + c[i].phase;
        x += c[i].radius * cos(a);
        y += c[i].radius * sin(a);
        if (centers) {
            centers[i + 1] = (EpiVec2){(float)x, (float)y};
        }
    }
    return (EpiVec2){(float)x, (float)y};
}
