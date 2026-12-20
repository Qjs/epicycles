#include "unity.h"

#include "core/fourier.h"

#include <math.h>
#include <stdlib.h>

#define TAU 6.28318530718f

void test_fft_roundtrip(void) {
    float re[64], im[64], r0[64], i0[64];
    unsigned s = 7;
    for (int i = 0; i < 64; ++i) {
        s = s * 1664525u + 1013904223u;
        r0[i] = re[i] = (float)(s >> 8) / 16777216.0f - 0.5f;
        s = s * 1664525u + 1013904223u;
        i0[i] = im[i] = (float)(s >> 8) / 16777216.0f - 0.5f;
    }
    epi_fft(re, im, 64, false);
    epi_fft(re, im, 64, true);
    for (int i = 0; i < 64; ++i) {
        TEST_ASSERT_FLOAT_WITHIN(1e-5f, r0[i], re[i]);
        TEST_ASSERT_FLOAT_WITHIN(1e-5f, i0[i], im[i]);
    }
}

static EpiVec2 *circle_samples(float cx, float r) {
    EpiVec2 *z = malloc(EPI_SAMPLES * sizeof(EpiVec2));
    for (int j = 0; j < EPI_SAMPLES; ++j) {
        const float a = TAU * (float)j / EPI_SAMPLES;
        z[j] = (EpiVec2){cx + r * cosf(a), r * sinf(a)};
    }
    return z;
}

void test_circle_path_is_one_circle(void) {
    EpiVec2 *z = circle_samples(0.0f, 0.8f);
    EpiCircle *c = malloc(EPI_SAMPLES * sizeof(EpiCircle));
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_fourier_circles(z, EPI_SAMPLES, c));
    TEST_ASSERT_EQUAL_INT(1, c[0].k);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.8f, c[0].radius);
    TEST_ASSERT_TRUE(c[1].radius < 1e-4f);
    free(c);
    free(z);
}

void test_offset_is_k0(void) {
    EpiVec2 *z = circle_samples(0.3f, 0.5f);
    EpiCircle *c = malloc(EPI_SAMPLES * sizeof(EpiCircle));
    epi_fourier_circles(z, EPI_SAMPLES, c);
    TEST_ASSERT_EQUAL_INT(1, c[0].k);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.5f, c[0].radius);
    TEST_ASSERT_EQUAL_INT(0, c[1].k);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.3f, c[1].radius);
    free(c);
    free(z);
}

void test_all_circles_reproduce_samples(void) {
    EpiVec2 *z = malloc(EPI_SAMPLES * sizeof(EpiVec2));
    for (int j = 0; j < EPI_SAMPLES; ++j) { /* unit square perimeter */
        const float u = 4.0f * (float)j / EPI_SAMPLES;
        const int side = (int)u;
        const float f = u - (float)side;
        const EpiVec2 corners[5] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 0}};
        z[j].x = corners[side].x + (corners[side + 1].x - corners[side].x) * f;
        z[j].y = corners[side].y + (corners[side + 1].y - corners[side].y) * f;
    }
    EpiCircle *c = malloc(EPI_SAMPLES * sizeof(EpiCircle));
    epi_fourier_circles(z, EPI_SAMPLES, c);
    for (int j = 0; j < EPI_SAMPLES; j += 97) {
        const EpiVec2 p = epi_fourier_eval(c, EPI_SAMPLES, (float)j / EPI_SAMPLES, NULL);
        TEST_ASSERT_FLOAT_WITHIN(1e-3f, z[j].x, p.x);
        TEST_ASSERT_FLOAT_WITHIN(1e-3f, z[j].y, p.y);
    }
    free(c);
    free(z);
}

void test_sorted_descending(void) {
    EpiVec2 *z = circle_samples(0.2f, 0.6f);
    for (int j = 0; j < EPI_SAMPLES; ++j) {
        z[j].y += 0.1f * sinf(TAU * 5.0f * (float)j / EPI_SAMPLES);
    }
    EpiCircle *c = malloc(EPI_SAMPLES * sizeof(EpiCircle));
    epi_fourier_circles(z, EPI_SAMPLES, c);
    for (int i = 0; i + 1 < EPI_SAMPLES; ++i) {
        TEST_ASSERT_TRUE(c[i].radius >= c[i + 1].radius);
    }
    free(c);
    free(z);
}

void test_eval_zero_circles_is_origin(void) {
    EpiCircle c = {1, 1.0f, 0.0f};
    EpiVec2 centers[1] = {{9, 9}};
    EpiVec2 p = epi_fourier_eval(&c, 0, 0.3f, centers);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, p.x);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, p.y);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, centers[0].x);
    p = epi_fourier_eval(&c, -3, 0.3f, NULL);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, p.x);
}
