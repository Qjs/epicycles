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
/* Built-in smooth closed curve, no pen-ups. */
void epi_drawing_demo(EpiDrawing *out);
/* Moves the arrays out of s (s is left empty). */
bool epi_drawing_from_share(EpiShare *s, EpiDrawing *out);
/* t in [0,1): false when sample floor(t * EPI_SAMPLES) is inside a pen-up range. */
bool epi_drawing_pen_down(const EpiDrawing *d, float t);
void epi_drawing_free(EpiDrawing *d);

#endif
