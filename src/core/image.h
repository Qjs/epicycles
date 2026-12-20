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
/* A dropped string worth fetching as an image: exactly one http(s) URL or a data:image/ URL
 * (scheme case-insensitive, surrounding whitespace allowed). */
bool epi_url_is_fetchable(const char *s);
#define EPI_MAX_FETCH_BYTES ((size_t)64 * 1024 * 1024)
/* Pasted or fetched image bytes we are willing to decode: 1..EPI_MAX_FETCH_BYTES. */
bool epi_fetch_size_ok(size_t n);
void epi_gray_free(EpiGray *g);

#endif
