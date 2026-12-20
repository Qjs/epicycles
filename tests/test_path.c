#include "unity.h"

#include "core/path.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static EpiPolyline poly_new(int n) {
    EpiPolyline p = {calloc((size_t)n, sizeof(EpiVec2)), n, calloc((size_t)n, 1)};
    memset(p.pen_down, 1, (size_t)n);
    p.pen_down[n - 1] = 0;
    return p;
}

void test_normalize_fits_unit_box(void) {
    EpiPolyline p = poly_new(4);
    p.pts[0] = (EpiVec2){10, 10};
    p.pts[1] = (EpiVec2){110, 10};
    p.pts[2] = (EpiVec2){110, 60};
    p.pts[3] = (EpiVec2){10, 60};
    epi_path_normalize(&p);
    TEST_ASSERT_FLOAT_WITHIN(1e-5f, -1.0f, p.pts[0].x);
    TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.5f, p.pts[0].y); /* top of the image is +y */
    TEST_ASSERT_FLOAT_WITHIN(1e-5f, 1.0f, p.pts[2].x);
    TEST_ASSERT_FLOAT_WITHIN(1e-5f, -0.5f, p.pts[2].y);
    epi_polyline_free(&p);
}

/* Closed unit square as a polyline whose closing segment is implicit. */
static EpiPolyline square(void) {
    EpiPolyline p = poly_new(4);
    p.pts[0] = (EpiVec2){0, 0};
    p.pts[1] = (EpiVec2){1, 0};
    p.pts[2] = (EpiVec2){1, 1};
    p.pts[3] = (EpiVec2){0, 1};
    return p;
}

void test_resample_equal_spacing(void) {
    EpiPolyline p = square();
    EpiVec2 *s = malloc(EPI_SAMPLES * sizeof(EpiVec2));
    EpiPenUp *pu = NULL;
    int npu = -1;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_path_resample(&p, EPI_SAMPLES, s, &pu, &npu));
    const float step = 4.0f / EPI_SAMPLES;
    for (int i = 0; i + 1 < EPI_SAMPLES; ++i) {
        /* Along straight edges the chord equals the step; at corners it is shorter, never longer. */
        const float d = hypotf(s[i + 1].x - s[i].x, s[i + 1].y - s[i].y);
        TEST_ASSERT_TRUE(d <= step * 1.01f);
        TEST_ASSERT_TRUE(d >= step * 0.70f);
    }
    TEST_ASSERT_EQUAL_FLOAT(0.0f, s[0].x);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, s[0].y);
    free(pu);
    free(s);
    epi_polyline_free(&p);
}

void test_resample_circle_on_circle(void) {
    EpiPolyline p = poly_new(360);
    for (int i = 0; i < 360; ++i) {
        const float a = (float)i * 6.2831853f / 360.0f;
        p.pts[i] = (EpiVec2){cosf(a), sinf(a)};
    }
    EpiVec2 *s = malloc(EPI_SAMPLES * sizeof(EpiVec2));
    EpiPenUp *pu = NULL;
    int npu = 0;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_path_resample(&p, EPI_SAMPLES, s, &pu, &npu));
    for (int i = 0; i < EPI_SAMPLES; ++i) {
        TEST_ASSERT_FLOAT_WITHIN(1e-3f, 1.0f, hypotf(s[i].x, s[i].y));
    }
    free(pu);
    free(s);
    epi_polyline_free(&p);
}

void test_resample_reports_jump_range(void) {
    /* Stroke A: (0,0)->(1,0); jump to (3,0); stroke B: (3,0)->(4,0); closing jump back to (0,0). */
    EpiPolyline p = poly_new(4);
    p.pts[0] = (EpiVec2){0, 0};
    p.pts[1] = (EpiVec2){1, 0};
    p.pts[2] = (EpiVec2){3, 0};
    p.pts[3] = (EpiVec2){4, 0};
    p.pen_down[0] = 1;
    p.pen_down[1] = 0;
    p.pen_down[2] = 1;
    EpiVec2 *s = malloc(EPI_SAMPLES * sizeof(EpiVec2));
    EpiPenUp *pu = NULL;
    int npu = 0;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_path_resample(&p, EPI_SAMPLES, s, &pu, &npu));
    TEST_ASSERT_EQUAL_INT(2, npu);
    for (int i = 0; i < npu; ++i) {
        TEST_ASSERT_TRUE(pu[i].end > pu[i].start);
        TEST_ASSERT_TRUE(pu[i].end <= EPI_SAMPLES);
        if (i > 0) {
            TEST_ASSERT_TRUE(pu[i].start >= pu[i - 1].end);
        }
    }
    /* Total length 8 (512 samples per unit): the middle jump covers arc 1..3, the closing jump 4..8. */
    TEST_ASSERT_INT_WITHIN(2, 512, pu[0].start);
    TEST_ASSERT_INT_WITHIN(2, 1536, pu[0].end);
    TEST_ASSERT_INT_WITHIN(2, 2048, pu[1].start);
    TEST_ASSERT_EQUAL_INT(EPI_SAMPLES, pu[1].end);
    free(pu);
    free(s);
    epi_polyline_free(&p);
}

void test_resample_single_point_fails(void) {
    EpiPolyline p = poly_new(1);
    EpiVec2 s[16];
    EpiPenUp *pu = NULL;
    int npu = 0;
    TEST_ASSERT_EQUAL_INT(EPI_ERR_NO_EDGES, epi_path_resample(&p, 16, s, &pu, &npu));
    TEST_ASSERT_NULL(pu);
    epi_polyline_free(&p);
}
