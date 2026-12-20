#ifndef EPI_CORE_TRACE_H
#define EPI_CORE_TRACE_H

#include "core/edges.h"
#include "core/types.h"

typedef struct { EpiVec2 *pts; int count; } EpiChain; /* pixel coordinates */

/* pen_down[i] != 0 means segment pts[i] -> pts[i+1] is a stroke; count-1 entries. */
typedef struct { EpiVec2 *pts; int count; unsigned char *pen_down; } EpiPolyline;

#define EPI_MAX_CHAINS 4000
#define EPI_MAX_PATH_POINTS 200000

/* Trace 8-connected edge pixels into chains of at least min_len points.
 * Keeps the longest EPI_MAX_CHAINS. Returns count (>= 0), or -1 on out-of-memory. */
int epi_trace_chains(const EpiEdgeMap *e, int min_len, EpiChain **out);
/* Order chains into one tour: longest first, then nearest unused chain end (flipping as needed).
 * Jumps between chains are pen-up segments. Keeps the longest chains while the total stays
 * within max_points (and EPI_MAX_PATH_POINTS); the longest chain is always kept.
 * EPI_ERR_NO_EDGES if n == 0. */
EpiStatus epi_trace_order(EpiChain *chains, int n, long max_points, EpiPolyline *out);
void epi_chains_free(EpiChain *c, int n);
void epi_polyline_free(EpiPolyline *p);

#endif
