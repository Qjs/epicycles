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
/* test_trace.c */
void test_trace_square_is_one_chain(void);
void test_trace_drops_short_chains(void);
void test_trace_two_shapes_one_jump(void);
void test_order_starts_with_longest(void);
void test_order_flips_chain_for_nearest_end(void);
void test_trace_caps_noise(void);
/* test_path.c */
void test_normalize_fits_unit_box(void);
void test_resample_equal_spacing(void);
void test_resample_circle_on_circle(void);
void test_resample_reports_jump_range(void);
void test_resample_single_point_fails(void);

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
    /* trace */
    RUN_TEST(test_trace_square_is_one_chain);
    RUN_TEST(test_trace_drops_short_chains);
    RUN_TEST(test_trace_two_shapes_one_jump);
    RUN_TEST(test_order_starts_with_longest);
    RUN_TEST(test_order_flips_chain_for_nearest_end);
    RUN_TEST(test_trace_caps_noise);
    /* path */
    RUN_TEST(test_normalize_fits_unit_box);
    RUN_TEST(test_resample_equal_spacing);
    RUN_TEST(test_resample_circle_on_circle);
    RUN_TEST(test_resample_reports_jump_range);
    RUN_TEST(test_resample_single_point_fails);
    return UNITY_END();
}
