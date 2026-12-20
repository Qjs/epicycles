#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

/* test_image.c */
void test_image_rejects_garbage(void);
void test_image_decodes_png_to_gray(void);
void test_image_downscales_long_side(void);
void test_image_keeps_small_images(void);
void test_image_extreme_aspect(void);
void test_image_alpha_becomes_silhouette(void);

/* test_edges.c */
void test_edges_flat_image_has_none(void);
void test_edges_square_outline(void);
void test_edges_are_thin(void);
void test_edges_more_detail_more_edges(void);
void test_detail_mappings_monotonic(void);

int main(void) {
    UNITY_BEGIN();
    /* image */
    RUN_TEST(test_image_rejects_garbage);
    RUN_TEST(test_image_decodes_png_to_gray);
    RUN_TEST(test_image_downscales_long_side);
    RUN_TEST(test_image_keeps_small_images);
    RUN_TEST(test_image_extreme_aspect);
    RUN_TEST(test_image_alpha_becomes_silhouette);
    /* edges */
    RUN_TEST(test_edges_flat_image_has_none);
    RUN_TEST(test_edges_square_outline);
    RUN_TEST(test_edges_are_thin);
    RUN_TEST(test_edges_more_detail_more_edges);
    RUN_TEST(test_detail_mappings_monotonic);
    return UNITY_END();
}
