#include "core/path.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void epi_path_normalize(EpiPolyline *p) {
    if (!p || p->count < 1) {
        return;
    }
    float minx = FLT_MAX, miny = FLT_MAX, maxx = -FLT_MAX, maxy = -FLT_MAX;
    for (int i = 0; i < p->count; ++i) {
        minx = fminf(minx, p->pts[i].x), maxx = fmaxf(maxx, p->pts[i].x);
        miny = fminf(miny, p->pts[i].y), maxy = fmaxf(maxy, p->pts[i].y);
    }
    const float cx = 0.5f * (minx + maxx), cy = 0.5f * (miny + maxy);
    const float side = fmaxf(maxx - minx, maxy - miny);
    const float s = side > 0.0f ? 2.0f / side : 1.0f;
    for (int i = 0; i < p->count; ++i) {
        p->pts[i].x = (p->pts[i].x - cx) * s;
        p->pts[i].y = -(p->pts[i].y - cy) * s;
    }
}

EpiStatus epi_path_resample(const EpiPolyline *p, int S, EpiVec2 *out, EpiPenUp **penups, int *penup_count) {
    *penups = NULL;
    *penup_count = 0;
    if (!p || p->count < 2 || S < 1) {
        return EPI_ERR_NO_EDGES;
    }
    const int n = p->count; /* n segments: i -> (i+1) % n, the last one closes the loop */
    double *cum = malloc((size_t)(n + 1) * sizeof(double));
    unsigned char *down_s = malloc((size_t)S);
    if (!cum || !down_s) {
        free(cum), free(down_s);
        return EPI_ERR_MEMORY;
    }
    cum[0] = 0.0;
    for (int i = 0; i < n; ++i) {
        const EpiVec2 a = p->pts[i], b = p->pts[(i + 1) % n];
        cum[i + 1] = cum[i] + hypot((double)b.x - a.x, (double)b.y - a.y);
    }
    const double total = cum[n];
    if (!(total > 0.0)) {
        free(cum), free(down_s);
        return EPI_ERR_NO_EDGES;
    }
    int seg = 0;
    for (int j = 0; j < S; ++j) {
        const double arc = total * j / S;
        while (seg < n - 1 && cum[seg + 1] <= arc) {
            ++seg;
        }
        const double len = cum[seg + 1] - cum[seg];
        const double u = len > 0.0 ? (arc - cum[seg]) / len : 0.0;
        const EpiVec2 a = p->pts[seg], b = p->pts[(seg + 1) % n];
        out[j].x = (float)(a.x + (b.x - a.x) * u);
        out[j].y = (float)(a.y + (b.y - a.y) * u);
        down_s[j] = (seg < n - 1 && p->pen_down[seg]) ? 1 : 0;
    }
    free(cum);

    int count = 0;
    for (int j = 0; j < S; ++j) {
        count += !down_s[j] && (j == 0 || down_s[j - 1]);
    }
    if (count > 0) {
        EpiPenUp *r = malloc((size_t)count * sizeof *r);
        if (!r) {
            free(down_s);
            return EPI_ERR_MEMORY;
        }
        int k = 0;
        for (int j = 0; j < S;) {
            if (down_s[j]) {
                ++j;
                continue;
            }
            const int start = j;
            while (j < S && !down_s[j]) {
                ++j;
            }
            r[k++] = (EpiPenUp){(unsigned short)start, (unsigned short)j};
        }
        *penups = r;
        *penup_count = count;
    }
    free(down_s);
    return EPI_OK;
}
