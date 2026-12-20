#include "unity.h"

#include "core/edges.h"
#include "core/image.h"
#include "fixtures.h"

#include <stdlib.h>

static int count_on(const EpiEdgeMap *e) {
    int n = 0;
    for (int i = 0; i < e->w * e->h; ++i) {
        n += e->on[i] != 0;
    }
    return n;
}

void test_edges_flat_image_has_none(void) {
    EpiGray g = {64, 64, malloc(64 * 64 * sizeof(float))};
    for (int i = 0; i < 64 * 64; ++i) {
        g.px[i] = 0.5f;
    }
    EpiEdgeMap e;
    TEST_ASSERT_EQUAL_INT(EPI_ERR_NO_EDGES, epi_edges_detect(&g, EPI_DETAIL_DEFAULT, &e));
    TEST_ASSERT_NOT_NULL(e.on);
    TEST_ASSERT_EQUAL_INT(0, count_on(&e));
    epi_edges_free(&e);
    epi_gray_free(&g);
}

static int dist_to_border(int x, int y) { /* rect 16..47 inclusive */
    int dx = abs(x - 16) < abs(x - 47) ? abs(x - 16) : abs(x - 47);
    int dy = abs(y - 16) < abs(y - 47) ? abs(y - 16) : abs(y - 47);
    bool inside_x = x >= 14 && x <= 49, inside_y = y >= 14 && y <= 49;
    if (inside_y && inside_x) {
        return dx < dy ? dx : dy;
    }
    return 99;
}

void test_edges_square_outline(void) {
    EpiGray g = fx_gray_filled_rect(64, 64, 16, 16, 48, 48);
    EpiEdgeMap e;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_edges_detect(&g, EPI_DETAIL_DEFAULT, &e));
    TEST_ASSERT_TRUE(count_on(&e) >= 100);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            if (e.on[y * 64 + x]) {
                TEST_ASSERT_TRUE_MESSAGE(dist_to_border(x, y) <= 2, "edge pixel far from the rect border");
            }
        }
    }
    epi_edges_free(&e);
    epi_gray_free(&g);
}

void test_edges_are_thin(void) {
    EpiGray g = fx_gray_filled_rect(64, 64, 16, 16, 48, 48);
    EpiEdgeMap e;
    epi_edges_detect(&g, EPI_DETAIL_DEFAULT, &e);
    for (int y = 0; y + 1 < 64; ++y) {
        for (int x = 0; x + 1 < 64; ++x) {
            int s = e.on[y * 64 + x] + e.on[y * 64 + x + 1] + e.on[(y + 1) * 64 + x] + e.on[(y + 1) * 64 + x + 1];
            TEST_ASSERT_TRUE_MESSAGE(s < 4, "2x2 block fully on: edges not thinned");
        }
    }
    epi_edges_free(&e);
    epi_gray_free(&g);
}

void test_edges_more_detail_more_edges(void) {
    EpiGray g = fx_gray_filled_rect(96, 96, 20, 20, 70, 70);
    unsigned s = 12345;
    for (int i = 0; i < 96 * 96; ++i) { /* faint noise */
        s = s * 1103515245u + 12345u;
        g.px[i] = g.px[i] * 0.8f + 0.2f * (float)((s >> 16) & 0xff) / 255.0f;
    }
    EpiEdgeMap lo, hi;
    epi_edges_detect(&g, 0.1f, &lo);
    epi_edges_detect(&g, 0.9f, &hi);
    TEST_ASSERT_TRUE(count_on(&hi) >= count_on(&lo));
    TEST_ASSERT_TRUE(count_on(&hi) > 0);
    epi_edges_free(&lo);
    epi_edges_free(&hi);
    epi_gray_free(&g);
}

void test_detail_mappings_monotonic(void) {
    TEST_ASSERT_TRUE(epi_detail_threshold(0.0f) > epi_detail_threshold(1.0f));
    TEST_ASSERT_TRUE(epi_detail_threshold(0.3f) >= epi_detail_threshold(0.7f));
    TEST_ASSERT_TRUE(epi_detail_min_chain(0.0f) >= epi_detail_min_chain(1.0f));
    TEST_ASSERT_TRUE(epi_detail_min_chain(1.0f) >= 2);
    TEST_ASSERT_TRUE(epi_detail_point_budget(0.0f) < epi_detail_point_budget(0.5f));
    TEST_ASSERT_TRUE(epi_detail_point_budget(0.5f) < epi_detail_point_budget(1.0f));
    TEST_ASSERT_TRUE(epi_detail_point_budget(0.0f) >= 200);
}
