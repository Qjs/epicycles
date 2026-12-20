#include "core/share.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define EPI_TAU 6.28318530717958647692

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static int b64_value(char ch) {
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 26;
    if (ch >= '0' && ch <= '9') return ch - '0' + 52;
    if (ch == '-') return 62;
    if (ch == '_') return 63;
    return -1;
}

size_t epi_base64url_encode(const unsigned char *in, size_t n, char *out, size_t cap) {
    const size_t len = (n / 3) * 4 + (n % 3 ? n % 3 + 1 : 0);
    if (!out || cap < len + 1) {
        return 0;
    }
    size_t o = 0;
    for (size_t i = 0; i < n; i += 3) {
        const unsigned v = (unsigned)in[i] << 16 | (i + 1 < n ? (unsigned)in[i + 1] << 8 : 0u) |
                           (i + 2 < n ? (unsigned)in[i + 2] : 0u);
        out[o++] = B64[(v >> 18) & 63];
        out[o++] = B64[(v >> 12) & 63];
        if (i + 1 < n) out[o++] = B64[(v >> 6) & 63];
        if (i + 2 < n) out[o++] = B64[v & 63];
    }
    out[o] = '\0';
    return o;
}

long epi_base64url_decode(const char *in, size_t n, unsigned char *out, size_t cap) {
    if (n % 4 == 1) {
        return -1;
    }
    const size_t len = (n / 4) * 3 + (n % 4 ? n % 4 - 1 : 0);
    if (len > cap) {
        return -1;
    }
    size_t o = 0;
    for (size_t i = 0; i < n; i += 4) {
        unsigned v = 0;
        const size_t chunk = n - i < 4 ? n - i : 4;
        for (size_t j = 0; j < 4; ++j) {
            int d = 0;
            if (j < chunk) {
                d = b64_value(in[i + j]);
                if (d < 0) {
                    return -1;
                }
            }
            v = v << 6 | (unsigned)d;
        }
        out[o++] = (unsigned char)(v >> 16);
        if (chunk > 2) out[o++] = (unsigned char)(v >> 8);
        if (chunk > 3) out[o++] = (unsigned char)v;
    }
    return (long)o;
}

static void put_u16(unsigned char *b, unsigned v) {
    b[0] = (unsigned char)(v & 0xff);
    b[1] = (unsigned char)(v >> 8);
}

static unsigned get_u16(const unsigned char *b) {
    return (unsigned)b[0] | (unsigned)b[1] << 8;
}

static int cmp_penup_len_desc(const void *pa, const void *pb) {
    const EpiPenUp *a = pa, *b = pb;
    const int la = a->end - a->start, lb = b->end - b->start;
    if (la != lb) return lb - la;
    return (int)a->start - (int)b->start;
}

static int cmp_penup_start(const void *pa, const void *pb) {
    return (int)((const EpiPenUp *)pa)->start - (int)((const EpiPenUp *)pb)->start;
}

size_t epi_share_encode(EpiStyle style, const EpiCircle *c, int n, const EpiPenUp *p, int np, char *out,
                        size_t cap) {
    if (!c || n < 1 || n > EPI_SAMPLES || (unsigned)style >= EPI_STYLE_COUNT || np < 0) {
        return 0;
    }
    float rmax = 0.0f;
    for (int i = 0; i < n; ++i) {
        rmax = fmaxf(rmax, c[i].radius);
    }
    if (!(rmax > 0.0f) || !isfinite(rmax)) {
        return 0;
    }
    EpiPenUp *keep = NULL;
    int nk = 0;
    if (p && np > 0) {
        keep = malloc((size_t)np * sizeof *keep);
        if (!keep) return 0;
        memcpy(keep, p, (size_t)np * sizeof *keep);
        qsort(keep, (size_t)np, sizeof *keep, cmp_penup_len_desc);
        nk = np < EPI_SHARE_MAX_PENUPS ? np : EPI_SHARE_MAX_PENUPS;
        qsort(keep, (size_t)nk, sizeof *keep, cmp_penup_start);
    }
    const size_t raw_len = 8 + 6 * (size_t)n + 1 + 4 * (size_t)nk;
    unsigned char *raw = malloc(raw_len);
    if (!raw) {
        free(keep);
        return 0;
    }
    raw[0] = EPI_SHARE_VERSION;
    raw[1] = (unsigned char)style;
    put_u16(raw + 2, (unsigned)n);
    memcpy(raw + 4, &rmax, 4); /* IEEE-754 float; host is little-endian (x86, wasm) */
    unsigned char *q = raw + 8;
    for (int i = 0; i < n; ++i, q += 6) {
        put_u16(q, (unsigned)(unsigned short)c[i].k);
        const long r = lround(65535.0 * c[i].radius / rmax);
        put_u16(q + 2, (unsigned)(r < 0 ? 0 : (r > 65535 ? 65535 : r)));
        double ph = fmod((double)c[i].phase, EPI_TAU);
        if (ph < 0.0) ph += EPI_TAU;
        put_u16(q + 4, (unsigned)(lround(ph / EPI_TAU * 65536.0) & 0xffff));
    }
    *q++ = (unsigned char)nk;
    for (int i = 0; i < nk; ++i, q += 4) {
        put_u16(q, keep[i].start);
        put_u16(q + 2, keep[i].end);
    }
    free(keep);
    const size_t len = epi_base64url_encode(raw, raw_len, out, cap);
    free(raw);
    return len;
}

bool epi_share_decode(const char *text, EpiShare *out) {
    memset(out, 0, sizeof *out);
    if (!text) return false;
    size_t n = 0;
    while (text[n] && b64_value(text[n]) >= 0) {
        ++n;
    }
    if (n == 0 || n > 64 * 1024) return false;
    const size_t cap = n; /* decoded is always shorter than the text */
    unsigned char *raw = malloc(cap);
    if (!raw) return false;
    const long len = epi_base64url_decode(text, n, raw, cap);
    bool ok = false;
    EpiShare s = {0};
    do {
        if (len < 9 || raw[0] != EPI_SHARE_VERSION || raw[1] >= EPI_STYLE_COUNT) break;
        const int cn = (int)get_u16(raw + 2);
        float rmax;
        memcpy(&rmax, raw + 4, 4);
        if (cn < 1 || cn > EPI_SAMPLES || !isfinite(rmax) || !(rmax > 0.0f)) break;
        const size_t pen_at = 8 + 6 * (size_t)cn;
        if ((size_t)len < pen_at + 1) break;
        const int pn = raw[pen_at];
        if ((size_t)len != pen_at + 1 + 4 * (size_t)pn) break;
        s.style = (EpiStyle)raw[1];
        s.circle_count = cn;
        s.circles = malloc((size_t)cn * sizeof *s.circles);
        if (!s.circles) break;
        const unsigned char *q = raw + 8;
        bool bad = false;
        for (int i = 0; i < cn; ++i, q += 6) {
            const short k = (short)get_u16(q);
            if (k < -EPI_SAMPLES / 2 || k >= EPI_SAMPLES / 2) bad = true;
            s.circles[i].k = k;
            s.circles[i].radius = rmax * (float)get_u16(q + 2) / 65535.0f;
            s.circles[i].phase = (float)(get_u16(q + 4) / 65536.0 * EPI_TAU);
        }
        if (bad) break;
        q = raw + pen_at + 1;
        if (pn > 0) {
            s.penups = malloc((size_t)pn * sizeof *s.penups);
            if (!s.penups) break;
            s.penup_count = pn;
            unsigned prev_end = 0;
            for (int i = 0; i < pn; ++i, q += 4) {
                const unsigned st = get_u16(q), en = get_u16(q + 2);
                if (st >= en || en > EPI_SAMPLES || st < prev_end) bad = true;
                s.penups[i] = (EpiPenUp){(unsigned short)st, (unsigned short)en};
                prev_end = en;
            }
            if (bad) break;
        }
        ok = true;
    } while (0);
    free(raw);
    if (!ok) {
        epi_share_free(&s);
        return false;
    }
    *out = s;
    return true;
}

void epi_share_free(EpiShare *s) {
    if (s) {
        free(s->circles);
        free(s->penups);
        memset(s, 0, sizeof *s);
    }
}
