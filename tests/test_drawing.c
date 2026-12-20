#include "unity.h"

#include "core/drawing.h"
#include "core/edges.h"
#include "core/image.h"
#include "fixtures.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

void test_pipeline_square_image(void) {
    EpiGray g = fx_gray_filled_rect(128, 128, 32, 32, 96, 96);
    EpiDrawing d;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_pipeline_run(&g, EPI_DETAIL_DEFAULT, &d));
    TEST_ASSERT_EQUAL_INT(EPI_SAMPLES, d.circle_count);
    TEST_ASSERT_TRUE(d.from_image);
    float minx = 9, maxx = -9, miny = 9, maxy = -9;
    for (int i = 0; i < 512; ++i) {
        const EpiVec2 p = epi_fourier_eval(d.circles, d.circle_count, (float)i / 512.0f, NULL);
        minx = fminf(minx, p.x), maxx = fmaxf(maxx, p.x), miny = fminf(miny, p.y), maxy = fmaxf(maxy, p.y);
    }
    TEST_ASSERT_FLOAT_WITHIN(0.1f, -1.0f, minx);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 1.0f, maxx);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, -1.0f, miny);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 1.0f, maxy);
    epi_drawing_free(&d);
    epi_gray_free(&g);
}

void test_pipeline_flat_image_no_edges(void) {
    EpiGray g = fx_gray_filled_rect(64, 64, 0, 0, 0, 0);
    EpiDrawing d;
    memset(&d, 0xAB, sizeof d);
    TEST_ASSERT_EQUAL_INT(EPI_ERR_NO_EDGES, epi_pipeline_run(&g, EPI_DETAIL_DEFAULT, &d));
    TEST_ASSERT_NULL(d.circles);
    TEST_ASSERT_EQUAL_INT(0, d.circle_count);
    epi_gray_free(&g);
}

void test_pipeline_single_dot_no_edges(void) {
    /* A 2x2 dot traces to a chain shorter than the minimum: no usable path. */
    EpiGray g = fx_gray_filled_rect(64, 64, 30, 30, 32, 32);
    EpiDrawing d;
    const EpiStatus st = epi_pipeline_run(&g, 0.0f, &d);
    TEST_ASSERT_EQUAL_INT(EPI_ERR_NO_EDGES, st);
    TEST_ASSERT_NULL(d.circles);
    epi_gray_free(&g);
}

void test_demo_is_closed_and_nonempty(void) {
    EpiDrawing d;
    epi_drawing_demo(&d);
    TEST_ASSERT_TRUE(d.circle_count >= 64);
    TEST_ASSERT_FALSE(d.from_image);
    TEST_ASSERT_EQUAL_INT(0, d.penup_count);
    const EpiVec2 a = epi_fourier_eval(d.circles, d.circle_count, 0.0f, NULL);
    const EpiVec2 b = epi_fourier_eval(d.circles, d.circle_count, 1.0f, NULL);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, a.x, b.x);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, a.y, b.y);
    float r = 0.0f;
    for (int i = 0; i < 64; ++i) {
        const EpiVec2 p = epi_fourier_eval(d.circles, d.circle_count, (float)i / 64.0f, NULL);
        r = fmaxf(r, hypotf(p.x, p.y));
    }
    TEST_ASSERT_TRUE(r > 0.5f && r < 1.5f);
    epi_drawing_free(&d);
}

void test_pen_down_respects_ranges(void) {
    EpiPenUp pu = {100, 200};
    EpiDrawing d = {0};
    d.penups = &pu;
    d.penup_count = 1;
    TEST_ASSERT_FALSE(epi_drawing_pen_down(&d, 150.0f / EPI_SAMPLES));
    TEST_ASSERT_TRUE(epi_drawing_pen_down(&d, 50.0f / EPI_SAMPLES));
    TEST_ASSERT_TRUE(epi_drawing_pen_down(&d, 200.0f / EPI_SAMPLES));
    TEST_ASSERT_FALSE(epi_drawing_pen_down(&d, 100.0f / EPI_SAMPLES));
}

void test_drawing_from_share_moves_arrays(void) {
    EpiShare s = {EPI_STYLE_INK, malloc(sizeof(EpiCircle)), 1, NULL, 0};
    s.circles[0] = (EpiCircle){1, 0.5f, 0.0f};
    EpiDrawing d;
    TEST_ASSERT_TRUE(epi_drawing_from_share(&s, &d));
    TEST_ASSERT_EQUAL_INT(1, d.circle_count);
    TEST_ASSERT_FALSE(d.from_image);
    TEST_ASSERT_NULL(s.circles);
    epi_drawing_free(&d);
}


void test_stroke_circle_reproduces(void) {
    EpiVec2 pts[200];
    for (int i = 0; i < 200; ++i) {
        const double a = 6.283185307179586 * i / 200.0;
        pts[i] = (EpiVec2){(float)(300 + 100 * cos(a)), (float)(300 + 100 * sin(a))};
    }
    EpiDrawing d;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_drawing_from_stroke(pts, 200, &d));
    TEST_ASSERT_EQUAL_INT(0, d.penup_count);
    TEST_ASSERT_FALSE(d.from_image);
    float r[64], mean = 0;
    for (int i = 0; i < 64; ++i) {
        const EpiVec2 p = epi_fourier_eval(d.circles, 128, (float)i / 64.0f, NULL);
        r[i] = sqrtf(p.x * p.x + p.y * p.y);
        mean += r[i] / 64.0f;
    }
    for (int i = 0; i < 64; ++i) {
        TEST_ASSERT_FLOAT_WITHIN(0.01f * mean, mean, r[i]);
    }
    epi_drawing_free(&d);
}

void test_stroke_open_has_one_penup(void) {
    EpiVec2 pts[100];
    for (int i = 0; i < 50; ++i) { /* upper half-circle, then lower one shifted down: an S */
        const double a = 3.141592653589793 * i / 49.0;
        pts[i] = (EpiVec2){(float)(200 + 50 * cos(a)), (float)(200 - 50 * sin(a))};
        pts[50 + i] = (EpiVec2){(float)(200 - 50 * cos(a)), (float)(300 + 50 * sin(a))};
    }
    EpiDrawing d;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_drawing_from_stroke(pts, 100, &d));
    TEST_ASSERT_EQUAL_INT(1, d.penup_count);
    epi_drawing_free(&d);
}

void test_stroke_too_short_rejected(void) {
    EpiVec2 few[7], tiny[20];
    for (int i = 0; i < 7; ++i) few[i] = (EpiVec2){(float)(i * 16), 0};
    for (int i = 0; i < 20; ++i) tiny[i] = (EpiVec2){(float)(i * 1.5), 0};
    EpiDrawing d;
    TEST_ASSERT_EQUAL_INT(EPI_ERR_NO_EDGES, epi_drawing_from_stroke(few, 7, &d));
    TEST_ASSERT_NULL(d.circles);
    TEST_ASSERT_EQUAL_INT(EPI_ERR_NO_EDGES, epi_drawing_from_stroke(tiny, 20, &d));
    TEST_ASSERT_EQUAL_INT(EPI_ERR_NO_EDGES, epi_drawing_from_stroke(NULL, 0, &d));
}

void test_stroke_identical_points_rejected(void) {
    EpiVec2 pts[50];
    for (int i = 0; i < 50; ++i) pts[i] = (EpiVec2){10, 10};
    EpiDrawing d;
    TEST_ASSERT_EQUAL_INT(EPI_ERR_NO_EDGES, epi_drawing_from_stroke(pts, 50, &d));
}

void test_stroke_sparse_flick_finite(void) {
    EpiVec2 pts[8];
    for (int i = 0; i < 8; ++i) pts[i] = (EpiVec2){(float)(i * 43), (float)(i * 10)};
    EpiDrawing d;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_drawing_from_stroke(pts, 8, &d));
    for (int i = 0; i < d.circle_count; ++i) {
        TEST_ASSERT_TRUE(isfinite(d.circles[i].radius) && isfinite(d.circles[i].phase));
    }
    epi_drawing_free(&d);
}
