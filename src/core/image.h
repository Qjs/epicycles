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
/* Abort a download whose announced total (0 = unknown) or received byte count passes the cap. */
bool epi_fetch_too_big(unsigned long long total, unsigned long long received);
/* Like epi_image_load_file, but EPI_ERR_DECODE without reading on if the file exceeds max_bytes. */
EpiStatus epi_image_load_file_limit(const char *path, int max_side, size_t max_bytes, EpiGray *out);
#define EPI_MSG_BLOCKED_DRAG "That site won't share the image. Right-click it, Copy image, then press Ctrl+V here."
/* Toast text for a failed load; from_url: the bytes came from a dragged link. */
const char *epi_load_error_message(EpiStatus st, bool from_url);
void epi_gray_free(EpiGray *g);

#endif
