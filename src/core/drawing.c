#include "core/drawing.h"

#include "core/edges.h"
#include "core/trace.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Samples -> circles into a fresh drawing (takes ownership of penups). */
static EpiStatus drawing_from_samples(const EpiVec2 *samples, EpiPenUp *penups, int penup_count, bool from_image,
                                      EpiDrawing *out) {
    EpiCircle *c = malloc(EPI_SAMPLES * sizeof(EpiCircle));
    if (!c) {
        free(penups);
        return EPI_ERR_MEMORY;
    }
    const EpiStatus st = epi_fourier_circles(samples, EPI_SAMPLES, c);
    if (st != EPI_OK) {
        free(c);
        free(penups);
        return st;
    }
    out->circles = c;
    out->circle_count = EPI_SAMPLES;
    out->penups = penups;
    out->penup_count = penup_count;
    out->from_image = from_image;
    return EPI_OK;
}

EpiStatus epi_pipeline_run(const EpiGray *g, float detail, EpiDrawing *out) {
    memset(out, 0, sizeof *out);
    EpiEdgeMap edges;
    EpiStatus st = epi_edges_detect(g, detail, &edges);
    if (st != EPI_OK) {
        epi_edges_free(&edges);
        return st;
    }
    EpiChain *chains = NULL;
    const int n = epi_trace_chains(&edges, epi_detail_min_chain(detail), &chains);
    epi_edges_free(&edges);
    if (n < 0) {
        return EPI_ERR_MEMORY;
    }
    EpiPolyline poly;
    st = epi_trace_order(chains, n, epi_detail_point_budget(detail), &poly);
    epi_chains_free(chains, n);
    if (st != EPI_OK) {
        return st;
    }
    epi_path_normalize(&poly);
    EpiVec2 *samples = malloc(EPI_SAMPLES * sizeof(EpiVec2));
    if (!samples) {
        epi_polyline_free(&poly);
        return EPI_ERR_MEMORY;
    }
    EpiPenUp *penups = NULL;
    int penup_count = 0;
    st = epi_path_resample(&poly, EPI_SAMPLES, samples, &penups, &penup_count);
    epi_polyline_free(&poly);
    if (st == EPI_OK) {
        st = drawing_from_samples(samples, penups, penup_count, true, out);
    }
    free(samples);
    return st;
}

void epi_drawing_demo(EpiDrawing *out) {
    memset(out, 0, sizeof *out);
    /* A heart with a little wobble: smooth, recognizable, and it needs a few dozen circles. */
    EpiVec2 *z = malloc(EPI_SAMPLES * sizeof(EpiVec2));
    if (!z) {
        return;
    }
    for (int j = 0; j < EPI_SAMPLES; ++j) {
        const double t = 6.283185307179586 * j / EPI_SAMPLES;
        const double s = sin(t);
        const double x = 16.0 * s * s * s;
        const double y = 13.0 * cos(t) - 5.0 * cos(2 * t) - 2.0 * cos(3 * t) - cos(4 * t);
        const double wob = 1.0 + 0.04 * sin(9 * t);
        z[j] = (EpiVec2){(float)(x * wob / 17.0), (float)(y * wob / 17.0 + 0.1)};
    }
    if (drawing_from_samples(z, NULL, 0, false, out) != EPI_OK) {
        memset(out, 0, sizeof *out);
    }
    free(z);
}

bool epi_drawing_from_share(EpiShare *s, EpiDrawing *out) {
    memset(out, 0, sizeof *out);
    if (!s || !s->circles || s->circle_count < 1) {
        return false;
    }
    out->circles = s->circles;
    out->circle_count = s->circle_count;
    out->penups = s->penups;
    out->penup_count = s->penup_count;
    out->from_image = false;
    memset(s, 0, sizeof *s);
    return true;
}

bool epi_drawing_pen_down(const EpiDrawing *d, float t) {
    if (!d || d->penup_count <= 0) {
        return true;
    }
    long j = (long)floorf(t * EPI_SAMPLES);
    j = j < 0 ? 0 : (j >= EPI_SAMPLES ? EPI_SAMPLES - 1 : j);
    int lo = 0, hi = d->penup_count - 1; /* ranges are sorted by start */
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (j < d->penups[mid].start) {
            hi = mid - 1;
        } else if (j >= d->penups[mid].end) {
            lo = mid + 1;
        } else {
            return false;
        }
    }
    return true;
}

void epi_drawing_free(EpiDrawing *d) {
    if (d) {
        free(d->circles);
        free(d->penups);
        memset(d, 0, sizeof *d);
    }
}
