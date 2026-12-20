#ifndef EPI_CORE_SHARE_H
#define EPI_CORE_SHARE_H

#include "core/fourier.h"
#include "core/path.h"
#include "core/types.h"

#define EPI_SHARE_VERSION 1
#define EPI_SHARE_MAX_PENUPS 255

typedef struct {
    EpiStyle style;
    EpiCircle *circles; int circle_count; /* sorted desc */
    EpiPenUp *penups; int penup_count;
} EpiShare;

/* Returns chars written (no NUL counted; out is NUL-terminated), 0 if cap is too small. */
size_t epi_base64url_encode(const unsigned char *in, size_t n, char *out, size_t cap);
/* Returns bytes written, -1 on an invalid character/length or if cap is too small. */
long epi_base64url_decode(const char *in, size_t n, unsigned char *out, size_t cap);

/* Payload v1 (little-endian): version u8, style u8, N u16, r_max f32,
 * N x (k i16, radius u16 linear in r/r_max, phase u16 over 2pi), P u8, P x (start u16, end u16).
 * Keeps the 255 longest pen-up ranges. Returns length, 0 on failure. */
size_t epi_share_encode(EpiStyle style, const EpiCircle *c, int n, const EpiPenUp *p, int np, char *out,
                        size_t cap);
/* Decodes up to the first char outside the base64url alphabet. On failure *out is zeroed. */
bool epi_share_decode(const char *text, EpiShare *out);
void epi_share_free(EpiShare *s);

#endif
