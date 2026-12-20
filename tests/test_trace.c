#include "unity.h"

#include "core/trace.h"

#include <math.h>
#include <stdlib.h>

static EpiEdgeMap map_new(int w, int h) {
    EpiEdgeMap e = {w, h, calloc((size_t)w * (size_t)h, 1)};
    return e;
}

static void map_square(EpiEdgeMap *e, int x0, int y0, int side) {
    for (int i = 0; i < side; ++i) {
        e->on[y0 * e->w + x0 + i] = 1;
        e->on[(y0 + side - 1) * e->w + x0 + i] = 1;
        e->on[(y0 + i) * e->w + x0] = 1;
        e->on[(y0 + i) * e->w + x0 + side - 1] = 1;
    }
}

void test_trace_square_is_one_chain(void) {
    EpiEdgeMap e = map_new(40, 40);
    map_square(&e, 10, 10, 20);
    EpiChain *c = NULL;
    TEST_ASSERT_EQUAL_INT(1, epi_trace_chains(&e, 5, &c));
    TEST_ASSERT_TRUE(c[0].count >= 76);
    epi_chains_free(c, 1);
    epi_edges_free(&e);
}

void test_trace_drops_short_chains(void) {
    EpiEdgeMap e = map_new(40, 40);
    map_square(&e, 10, 10, 20);
    e.on[2 * 40 + 2] = 1;
    e.on[2 * 40 + 35] = 1;
    e.on[36 * 40 + 3] = 1;
    EpiChain *c = NULL;
    TEST_ASSERT_EQUAL_INT(1, epi_trace_chains(&e, 5, &c));
    epi_chains_free(c, 1);
    epi_edges_free(&e);
}

void test_trace_two_shapes_one_jump(void) {
    EpiEdgeMap e = map_new(80, 40);
    map_square(&e, 5, 5, 20);
    map_square(&e, 50, 5, 20);
    EpiChain *c = NULL;
    const int n = epi_trace_chains(&e, 5, &c);
    TEST_ASSERT_EQUAL_INT(2, n);
    EpiPolyline p;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_trace_order(c, n, EPI_MAX_PATH_POINTS, &p));
    int jumps = 0;
    for (int i = 0; i + 1 < p.count; ++i) {
        jumps += p.pen_down[i] == 0;
    }
    TEST_ASSERT_EQUAL_INT(1, jumps);
    epi_polyline_free(&p);
    epi_chains_free(c, n);
    epi_edges_free(&e);
}

void test_order_starts_with_longest(void) {
    EpiEdgeMap e = map_new(80, 40);
    map_square(&e, 2, 2, 8);    /* small */
    map_square(&e, 40, 5, 30);  /* big */
    EpiChain *c = NULL;
    const int n = epi_trace_chains(&e, 5, &c);
    TEST_ASSERT_EQUAL_INT(2, n);
    EpiPolyline p;
    epi_trace_order(c, n, EPI_MAX_PATH_POINTS, &p);
    TEST_ASSERT_TRUE(p.pts[0].x >= 40.0f);
    epi_polyline_free(&p);
    epi_chains_free(c, n);
    epi_edges_free(&e);
}

void test_order_flips_chain_for_nearest_end(void) {
    EpiChain c[2];
    c[0].count = 11;
    c[0].pts = malloc(11 * sizeof(EpiVec2));
    for (int i = 0; i <= 10; ++i) {
        c[0].pts[i] = (EpiVec2){(float)i, 0.0f};
    }
    c[1].count = 9; /* stored 30 -> 22: its near end (22) is last, so it must be flipped */
    c[1].pts = malloc(9 * sizeof(EpiVec2));
    for (int i = 0; i < 9; ++i) {
        c[1].pts[i] = (EpiVec2){(float)(30 - i), 0.0f};
    }
    EpiPolyline p;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_trace_order(c, 2, EPI_MAX_PATH_POINTS, &p));
    TEST_ASSERT_EQUAL_INT(20, p.count);
    /* The longest chain may be walked either way; whichever end it finishes on, the next point is the nearest end. */
    const float end = p.pts[10].x;
    const float next = p.pts[11].x;
    TEST_ASSERT_EQUAL_FLOAT(10.0f, end);
    TEST_ASSERT_EQUAL_FLOAT(22.0f, next);
    TEST_ASSERT_EQUAL_INT(0, p.pen_down[10]);
    epi_polyline_free(&p);
    free(c[0].pts);
    free(c[1].pts);
}

void test_trace_caps_noise(void) {
    EpiEdgeMap e = map_new(256, 256);
    for (int y = 0; y < 256; y += 2) { /* ~10k separate 2-pixel dashes: more than EPI_MAX_CHAINS */
        for (int x = 0; x + 1 < 256; x += 3) {
            e.on[y * 256 + x] = e.on[y * 256 + x + 1] = 1;
        }
    }
    EpiChain *c = NULL;
    const int n = epi_trace_chains(&e, 2, &c);
    TEST_ASSERT_EQUAL_INT(EPI_MAX_CHAINS, n);
    EpiPolyline p;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_trace_order(c, n, EPI_MAX_PATH_POINTS, &p));
    TEST_ASSERT_TRUE(p.count <= EPI_MAX_PATH_POINTS);
    TEST_ASSERT_EQUAL_INT(2 * EPI_MAX_CHAINS, p.count);
    epi_polyline_free(&p);
    epi_chains_free(c, n);
    epi_edges_free(&e);
}

static EpiChain line_chain(int len, float y) {
    EpiChain c = {malloc((size_t)len * sizeof(EpiVec2)), len};
    for (int i = 0; i < len; ++i) {
        c.pts[i] = (EpiVec2){(float)i, y};
    }
    return c;
}

void test_order_respects_point_budget(void) {
    EpiChain c[3] = {line_chain(30, 0.0f), line_chain(100, 10.0f), line_chain(50, 20.0f)};
    EpiPolyline p;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_trace_order(c, 3, 160, &p));
    TEST_ASSERT_EQUAL_INT(150, p.count); /* 100 + 50; the 30-point chain would exceed the budget */
    epi_polyline_free(&p);
    for (int i = 0; i < 3; ++i) {
        free(c[i].pts);
    }
}

void test_order_keeps_longest_even_over_budget(void) {
    EpiChain c[2] = {line_chain(300, 0.0f), line_chain(20, 5.0f)};
    EpiPolyline p;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_trace_order(c, 2, 100, &p));
    TEST_ASSERT_EQUAL_INT(300, p.count);
    epi_polyline_free(&p);
    free(c[0].pts);
    free(c[1].pts);
}
