#ifndef EPI_CORE_TYPES_H
#define EPI_CORE_TYPES_H

#include <stdbool.h>
#include <stddef.h>

typedef struct { float x, y; } EpiVec2;

typedef enum { EPI_STYLE_NEON = 0, EPI_STYLE_RAINBOW = 1, EPI_STYLE_INK = 2, EPI_STYLE_COUNT } EpiStyle;

/* Row-major grayscale image, 0 = black .. 1 = white. */
typedef struct { int w, h; float *px; } EpiGray;

typedef enum { EPI_OK = 0, EPI_ERR_DECODE, EPI_ERR_NO_EDGES, EPI_ERR_MEMORY } EpiStatus;

#define EPI_MAX_IMAGE_SIDE 512
#define EPI_SAMPLES 4096

#endif
