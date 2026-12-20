#include "unity.h"

#include "core/share.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

void test_base64url_known_vectors(void) {
    char out[16];
    TEST_ASSERT_EQUAL_size_t(0, epi_base64url_encode((const unsigned char *)"", 0, out, sizeof out));
    TEST_ASSERT_EQUAL_STRING("", out);
    epi_base64url_encode((const unsigned char *)"f", 1, out, sizeof out);
    TEST_ASSERT_EQUAL_STRING("Zg", out);
    epi_base64url_encode((const unsigned char *)"foob", 4, out, sizeof out);
    TEST_ASSERT_EQUAL_STRING("Zm9vYg", out);
    const unsigned char b[2] = {0xFB, 0xFF};
    epi_base64url_encode(b, 2, out, sizeof out);
    TEST_ASSERT_EQUAL_STRING("-_8", out);
    unsigned char back[8];
    TEST_ASSERT_EQUAL_INT(2, epi_base64url_decode("-_8", 3, back, sizeof back));
    TEST_ASSERT_EQUAL_HEX8(0xFB, back[0]);
    TEST_ASSERT_EQUAL_HEX8(0xFF, back[1]);
    TEST_ASSERT_EQUAL_INT(-1, epi_base64url_decode("Z", 1, back, sizeof back)); /* impossible length */
    TEST_ASSERT_EQUAL_INT(-1, epi_base64url_decode("Zm+v", 4, back, sizeof back)); /* '+' is not url-safe */
}

/* Circles of a unit square, sorted desc. */
static EpiCircle *square_circles(void) {
    EpiVec2 *z = malloc(EPI_SAMPLES * sizeof(EpiVec2));
    for (int j = 0; j < EPI_SAMPLES; ++j) {
        const float u = 4.0f * (float)j / EPI_SAMPLES;
        const int side = (int)u;
        const float f = u - (float)side;
        const EpiVec2 k[5] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}, {-1, -1}};
        z[j] = (EpiVec2){k[side].x + (k[side + 1].x - k[side].x) * f, k[side].y + (k[side + 1].y - k[side].y) * f};
    }
    EpiCircle *c = malloc(EPI_SAMPLES * sizeof(EpiCircle));
    epi_fourier_circles(z, EPI_SAMPLES, c);
    free(z);
    return c;
}

void test_share_roundtrip_exact_fields(void) {
    EpiCircle *c = square_circles();
    EpiPenUp pu[2] = {{100, 300}, {3000, 4096}};
    char *text = malloc(8192);
    TEST_ASSERT_TRUE(epi_share_encode(EPI_STYLE_RAINBOW, c, 64, pu, 2, text, 8192) > 0);
    EpiShare s;
    TEST_ASSERT_TRUE(epi_share_decode(text, &s));
    TEST_ASSERT_EQUAL_INT(EPI_STYLE_RAINBOW, s.style);
    TEST_ASSERT_EQUAL_INT(64, s.circle_count);
    for (int i = 0; i < 64; ++i) {
        TEST_ASSERT_EQUAL_INT(c[i].k, s.circles[i].k);
    }
    TEST_ASSERT_EQUAL_INT(2, s.penup_count);
    TEST_ASSERT_EQUAL_UINT16(100, s.penups[0].start);
    TEST_ASSERT_EQUAL_UINT16(300, s.penups[0].end);
    TEST_ASSERT_EQUAL_UINT16(3000, s.penups[1].start);
    TEST_ASSERT_EQUAL_UINT16(4096, s.penups[1].end);
    epi_share_free(&s);
    free(text);
    free(c);
}

void test_share_error_bound(void) {
    EpiCircle *c = square_circles();
    char *text = malloc(16384);
    TEST_ASSERT_TRUE(epi_share_encode(EPI_STYLE_NEON, c, 512, NULL, 0, text, 16384) > 0);
    EpiShare s;
    TEST_ASSERT_TRUE(epi_share_decode(text, &s));
    float worst = 0.0f;
    for (int i = 0; i < 256; ++i) {
        const float t = (float)i / 256.0f;
        const EpiVec2 a = epi_fourier_eval(c, 512, t, NULL);
        const EpiVec2 b = epi_fourier_eval(s.circles, s.circle_count, t, NULL);
        worst = fmaxf(worst, hypotf(a.x - b.x, a.y - b.y));
    }
    TEST_ASSERT_TRUE_MESSAGE(worst < 0.003f, "quantization error too large");
    epi_share_free(&s);
    free(text);
    free(c);
}

void test_share_keeps_255_longest_penups(void) {
    EpiCircle c[1] = {{1, 1.0f, 0.0f}};
    EpiPenUp pu[300];
    for (int i = 0; i < 300; ++i) { /* non-overlapping: every 7th is short (2), the rest long (10) */
        const int start = i * 13;
        const int len = (i % 7 == 3 && i < 7 * 45) ? 2 : 10;
        pu[i] = (EpiPenUp){(unsigned short)start, (unsigned short)(start + len)};
    }
    char *text = malloc(16384);
    TEST_ASSERT_TRUE(epi_share_encode(EPI_STYLE_NEON, c, 1, pu, 300, text, 16384) > 0);
    EpiShare s;
    TEST_ASSERT_TRUE(epi_share_decode(text, &s));
    TEST_ASSERT_EQUAL_INT(255, s.penup_count);
    for (int i = 0; i < s.penup_count; ++i) {
        TEST_ASSERT_EQUAL_INT(10, s.penups[i].end - s.penups[i].start);
        if (i > 0) {
            TEST_ASSERT_TRUE(s.penups[i].start > s.penups[i - 1].start);
        }
    }
    epi_share_free(&s);
    free(text);
}

void test_share_size(void) {
    EpiCircle *c = square_circles();
    char *text = malloc(8192);
    const size_t n = epi_share_encode(EPI_STYLE_NEON, c, 128, NULL, 0, text, 8192);
    TEST_ASSERT_TRUE(n > 0);
    TEST_ASSERT_TRUE(n <= 1040);
    TEST_ASSERT_EQUAL_size_t(n, strlen(text));
    free(text);
    free(c);
}

static void expect_reject(const char *text) {
    EpiShare s;
    memset(&s, 0xAB, sizeof s);
    TEST_ASSERT_FALSE_MESSAGE(epi_share_decode(text, &s), text);
    TEST_ASSERT_NULL(s.circles);
    TEST_ASSERT_NULL(s.penups);
    TEST_ASSERT_EQUAL_INT(0, s.circle_count);
}

/* Build a raw payload and base64url it. */
static void raw_to_text(const unsigned char *raw, size_t n, char *out, size_t cap) {
    epi_base64url_encode(raw, n, out, cap);
}

void test_share_rejects_garbage(void) {
    expect_reject("");
    expect_reject("!!!!");
    expect_reject("AQ");
    char text[256];
    /* version 2 */
    unsigned char v2[] = {2, 0, 1, 0, 0, 0, 128, 63, 1, 0, 255, 255, 0, 0, 0};
    raw_to_text(v2, sizeof v2, text, sizeof text);
    expect_reject(text);
    /* style 7 */
    unsigned char st[] = {1, 7, 1, 0, 0, 0, 128, 63, 1, 0, 255, 255, 0, 0, 0};
    raw_to_text(st, sizeof st, text, sizeof text);
    expect_reject(text);
    /* N claims 500 but only 1 circle present */
    unsigned char big[] = {1, 0, 0xF4, 0x01, 0, 0, 128, 63, 1, 0, 255, 255, 0, 0, 0};
    raw_to_text(big, sizeof big, text, sizeof text);
    expect_reject(text);
    /* pen-up end 5000 > EPI_SAMPLES */
    unsigned char pe[] = {1, 0, 1, 0, 0, 0, 128, 63, 1, 0, 255, 255, 0, 0, 1, 10, 0, 0x88, 0x13};
    raw_to_text(pe, sizeof pe, text, sizeof text);
    expect_reject(text);
    /* trailing junk bytes after a complete payload */
    unsigned char tail[] = {1, 0, 1, 0, 0, 0, 128, 63, 1, 0, 255, 255, 0, 0, 0, 9, 9};
    raw_to_text(tail, sizeof tail, text, sizeof text);
    expect_reject(text);
    /* N = 0 */
    unsigned char zero[] = {1, 0, 0, 0, 0, 0, 128, 63, 0};
    raw_to_text(zero, sizeof zero, text, sizeof text);
    expect_reject(text);
    /* r_max NaN */
    unsigned char nan[] = {1, 0, 1, 0, 0, 0, 192, 127, 1, 0, 255, 255, 0, 0, 0};
    raw_to_text(nan, sizeof nan, text, sizeof text);
    expect_reject(text);
}

void test_share_ignores_trailing_params(void) {
    EpiCircle c[2] = {{1, 0.8f, 0.5f}, {-2, 0.1f, 1.0f}};
    char text[256];
    const size_t n = epi_share_encode(EPI_STYLE_INK, c, 2, NULL, 0, text, sizeof text - 16);
    TEST_ASSERT_TRUE(n > 0);
    strcat(text, "&utm=x");
    EpiShare s;
    TEST_ASSERT_TRUE(epi_share_decode(text, &s));
    TEST_ASSERT_EQUAL_INT(2, s.circle_count);
    TEST_ASSERT_EQUAL_INT(EPI_STYLE_INK, s.style);
    epi_share_free(&s);
}
