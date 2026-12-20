#ifndef EPI_CORE_EDGES_H
#define EPI_CORE_EDGES_H

#include "core/types.h"

typedef struct { int w, h; unsigned char *on; } EpiEdgeMap; /* 1 = edge pixel */

#define EPI_DETAIL_DEFAULT 0.5f

/* Blur, Sobel, non-max suppression, threshold. detail in [0,1]: higher keeps more edges.
 * Returns EPI_ERR_NO_EDGES (with a valid all-zero map) when nothing survives. */
EpiStatus epi_edges_detect(const EpiGray *g, float detail, EpiEdgeMap *out);
void epi_edges_free(EpiEdgeMap *e);

/* Threshold as a fraction of the image's strongest gradient; decreasing in detail. */
float epi_detail_threshold(float detail);
/* Shortest chain (pixels) kept by tracing; non-increasing in detail, >= 2. */
int epi_detail_min_chain(float detail);
/* Total traced points kept (longest chains first); increasing in detail. Few, long strokes
 * are what a modest number of circles can draw recognizably. */
long epi_detail_point_budget(float detail);

#endif
