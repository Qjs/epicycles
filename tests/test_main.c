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

int main(void) {
    UNITY_BEGIN();
    /* image */
    RUN_TEST(test_image_rejects_garbage);
    RUN_TEST(test_image_decodes_png_to_gray);
    RUN_TEST(test_image_downscales_long_side);
    RUN_TEST(test_image_keeps_small_images);
    RUN_TEST(test_image_extreme_aspect);
    RUN_TEST(test_image_alpha_becomes_silhouette);
    return UNITY_END();
}
