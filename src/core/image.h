#ifndef EPI_CORE_IMAGE_H
#define EPI_CORE_IMAGE_H

#include "core/types.h"

#include <stdbool.h>

/* Decode PNG/JPEG/GIF/BMP/TGA bytes, flatten alpha onto white, convert to luma and
 * box-downscale so the long side is at most max_side. On failure out is zeroed. */
EpiStatus epi_image_from_memory(const unsigned char *bytes, size_t len, int max_side, EpiGray *out);
EpiStatus epi_image_load_file(const char *path, int max_side, EpiGray *out);
/* True only for SDL's web drop copies (/tmp/filedrop/...), which the app may delete after decoding.
 * A native drop is the user's own file and must never be removed. */
bool epi_drop_path_is_temp(const char *path);
void epi_gray_free(EpiGray *g);

#endif
