#ifndef EPI_CORE_IMAGE_H
#define EPI_CORE_IMAGE_H

#include "core/types.h"

/* Decode PNG/JPEG/GIF/BMP/TGA bytes, flatten alpha onto white, convert to luma and
 * box-downscale so the long side is at most max_side. On failure out is zeroed. */
EpiStatus epi_image_from_memory(const unsigned char *bytes, size_t len, int max_side, EpiGray *out);
EpiStatus epi_image_load_file(const char *path, int max_side, EpiGray *out);
void epi_gray_free(EpiGray *g);

#endif
