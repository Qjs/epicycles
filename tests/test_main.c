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
/* test_fourier.c */
void test_fft_roundtrip(void);
void test_circle_path_is_one_circle(void);
void test_offset_is_k0(void);
void test_all_circles_reproduce_samples(void);
void test_sorted_descending(void);
void test_eval_zero_circles_is_origin(void);
/* test_share.c */
void test_base64url_known_vectors(void);
void test_share_roundtrip_exact_fields(void);
void test_share_error_bound(void);
void test_share_keeps_255_longest_penups(void);
void test_share_size(void);
void test_share_rejects_garbage(void);
void test_share_ignores_trailing_params(void);
/* test_drawing.c */
void test_pipeline_square_image(void);
void test_pipeline_flat_image_no_edges(void);
void test_pipeline_single_dot_no_edges(void);
void test_demo_is_closed_and_nonempty(void);
void test_pen_down_respects_ranges(void);
void test_drawing_from_share_moves_arrays(void);
/* test_controls.c */
void test_circles_slider_roundtrip(void);
void test_circles_clamp(void);
void test_phase_wraps(void);
/* test_trace.c (budget) */
void test_order_respects_point_budget(void);
void test_order_keeps_longest_even_over_budget(void);
/* final review fixes */
void test_image_light_shape_on_alpha_has_contrast(void);
void test_drop_temp_path_only_under_filedrop(void);
/* free draw */
void test_stroke_circle_reproduces(void);
void test_stroke_open_has_one_penup(void);
void test_stroke_too_short_rejected(void);
void test_stroke_identical_points_rejected(void);
void test_stroke_sparse_flick_finite(void);
/* loading guards */
void test_url_is_fetchable(void);
void test_fetch_size_ok(void);
/* review fixes 2 */
void test_load_file_respects_byte_limit(void);
void test_fetch_too_big(void);
void test_load_error_messages(void);
void test_load_generation_discards_stale(void);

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
    /* fourier */
    RUN_TEST(test_fft_roundtrip);
    RUN_TEST(test_circle_path_is_one_circle);
    RUN_TEST(test_offset_is_k0);
    RUN_TEST(test_all_circles_reproduce_samples);
    RUN_TEST(test_sorted_descending);
    RUN_TEST(test_eval_zero_circles_is_origin);
    /* share */
    RUN_TEST(test_base64url_known_vectors);
    RUN_TEST(test_share_roundtrip_exact_fields);
    RUN_TEST(test_share_error_bound);
    RUN_TEST(test_share_keeps_255_longest_penups);
    RUN_TEST(test_share_size);
    RUN_TEST(test_share_rejects_garbage);
    RUN_TEST(test_share_ignores_trailing_params);
    /* test_drawing.c */
    RUN_TEST(test_pipeline_square_image);
    RUN_TEST(test_pipeline_flat_image_no_edges);
    RUN_TEST(test_pipeline_single_dot_no_edges);
    RUN_TEST(test_demo_is_closed_and_nonempty);
    RUN_TEST(test_pen_down_respects_ranges);
    RUN_TEST(test_drawing_from_share_moves_arrays);
    /* test_controls.c */
    RUN_TEST(test_circles_slider_roundtrip);
    RUN_TEST(test_circles_clamp);
    RUN_TEST(test_phase_wraps);
    /* trace budget */
    RUN_TEST(test_order_respects_point_budget);
    RUN_TEST(test_order_keeps_longest_even_over_budget);
    RUN_TEST(test_image_light_shape_on_alpha_has_contrast);
    RUN_TEST(test_drop_temp_path_only_under_filedrop);
    RUN_TEST(test_stroke_circle_reproduces);
    RUN_TEST(test_stroke_open_has_one_penup);
    RUN_TEST(test_stroke_too_short_rejected);
    RUN_TEST(test_stroke_identical_points_rejected);
    RUN_TEST(test_stroke_sparse_flick_finite);
    RUN_TEST(test_url_is_fetchable);
    RUN_TEST(test_fetch_size_ok);
    RUN_TEST(test_load_file_respects_byte_limit);
    RUN_TEST(test_fetch_too_big);
    RUN_TEST(test_load_error_messages);
    RUN_TEST(test_load_generation_discards_stale);
    return UNITY_END();
}
