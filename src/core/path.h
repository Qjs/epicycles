#ifndef EPI_CORE_PATH_H
#define EPI_CORE_PATH_H

#include "core/trace.h"
#include "core/types.h"

/* Sample-index interval [start, end) where the pen is lifted; end <= EPI_SAMPLES. */
typedef struct { unsigned short start, end; } EpiPenUp;

/* Centre the bounding box on (0,0), scale the longest side to 2 (fits [-1,1]),
 * and flip y so image y-down becomes y-up. */
void epi_path_normalize(EpiPolyline *p);

/* Treat the polyline as closed (last -> first is a pen-up segment) and place S samples
 * at equal arc length starting at pts[0]. Every maximal run of samples lying on pen-up
 * segments becomes one EpiPenUp (sorted by start; caller frees *penups).
 * EPI_ERR_NO_EDGES if the total length is zero. */
EpiStatus epi_path_resample(const EpiPolyline *p, int S, EpiVec2 *out, EpiPenUp **penups, int *penup_count);

#endif
