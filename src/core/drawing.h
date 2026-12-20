#ifndef EPI_CORE_DRAWING_H
#define EPI_CORE_DRAWING_H

#include "core/fourier.h"
#include "core/path.h"
#include "core/share.h"
#include "core/types.h"

typedef struct {
    EpiCircle *circles; int circle_count; /* sorted desc; EPI_SAMPLES for images, fewer for links */
    EpiPenUp *penups; int penup_count;
    bool from_image;                      /* false for demo/link: Detail is disabled */
} EpiDrawing;

/* Edges -> chains -> ordered path -> normalize -> resample -> FFT. out is zeroed on failure. */
EpiStatus epi_pipeline_run(const EpiGray *g, float detail, EpiDrawing *out);
#define EPI_STROKE_MIN_POINTS 8
#define EPI_STROKE_MIN_LENGTH 40.0f
#define EPI_STROKE_CLOSE_FRACTION 0.05f
/* One hand-drawn stroke (window pixels, y down) -> circles. The return leg to the start is a pen-up
 * unless the stroke ends within EPI_STROKE_CLOSE_FRACTION of its size from where it began.
 * EPI_ERR_NO_EDGES if it has fewer than EPI_STROKE_MIN_POINTS points or is shorter than
 * EPI_STROKE_MIN_LENGTH px. out is zeroed on failure. */
EpiStatus epi_drawing_from_stroke(const EpiVec2 *pts, int n, EpiDrawing *out);
/* Built-in smooth closed curve, no pen-ups. */
void epi_drawing_demo(EpiDrawing *out);
/* Moves the arrays out of s (s is left empty). */
bool epi_drawing_from_share(EpiShare *s, EpiDrawing *out);
/* t in [0,1): false when sample floor(t * EPI_SAMPLES) is inside a pen-up range. */
bool epi_drawing_pen_down(const EpiDrawing *d, float t);
void epi_drawing_free(EpiDrawing *d);

#endif
