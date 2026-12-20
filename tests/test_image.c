#define _POSIX_C_SOURCE 200809L
#include "unity.h"

#include "core/image.h"
#include "fixtures.h"

#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <unistd.h>

void test_image_rejects_garbage(void) {
    const char *junk = "not an image";
    EpiGray g = {7, 7, (float *)1};
    TEST_ASSERT_EQUAL_INT(EPI_ERR_DECODE, epi_image_from_memory((const unsigned char *)junk, strlen(junk), 512, &g));
    TEST_ASSERT_NULL(g.px);
    TEST_ASSERT_EQUAL_INT(0, g.w);
}

void test_image_decodes_png_to_gray(void) {
    int len = 0;
    unsigned char *png = fx_png_solid(4, 4, 255, 0, 0, &len);
    EpiGray g;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_image_from_memory(png, (size_t)len, 512, &g));
    TEST_ASSERT_EQUAL_INT(4, g.w);
    TEST_ASSERT_EQUAL_INT(4, g.h);
    for (int i = 0; i < 16; ++i) {
        TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.299f, g.px[i]);
    }
    epi_gray_free(&g);
    free(png);
}

void test_image_downscales_long_side(void) {
    int len = 0;
    unsigned char *png = fx_png_solid(2000, 500, 10, 10, 10, &len);
    EpiGray g;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_image_from_memory(png, (size_t)len, 512, &g));
    TEST_ASSERT_EQUAL_INT(512, g.w);
    TEST_ASSERT_EQUAL_INT(128, g.h);
    epi_gray_free(&g);
    free(png);
}

void test_image_keeps_small_images(void) {
    int len = 0;
    unsigned char *png = fx_png_solid(300, 200, 10, 10, 10, &len);
    EpiGray g;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_image_from_memory(png, (size_t)len, 512, &g));
    TEST_ASSERT_EQUAL_INT(300, g.w);
    TEST_ASSERT_EQUAL_INT(200, g.h);
    epi_gray_free(&g);
    free(png);
}

void test_image_extreme_aspect(void) {
    int len = 0;
    unsigned char *png = fx_png_solid(4000, 1, 10, 10, 10, &len);
    EpiGray g;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_image_from_memory(png, (size_t)len, 512, &g));
    TEST_ASSERT_EQUAL_INT(512, g.w);
    TEST_ASSERT_EQUAL_INT(1, g.h);
    epi_gray_free(&g);
    free(png);
}

void test_image_alpha_becomes_silhouette(void) {
    unsigned char rgba[8 * 8 * 4];
    memset(rgba, 0, sizeof rgba); /* RGB black everywhere */
    for (int y = 2; y < 6; ++y) {
        for (int x = 2; x < 6; ++x) {
            rgba[(y * 8 + x) * 4 + 3] = 255;
        }
    }
    int len = 0;
    unsigned char *png = fx_png_rgba(8, 8, rgba, &len);
    EpiGray g;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_image_from_memory(png, (size_t)len, 512, &g));
    TEST_ASSERT_TRUE(g.px[3 * 8 + 3] < 0.1f);
    TEST_ASSERT_TRUE(g.px[0] > 0.9f);
    TEST_ASSERT_TRUE(g.px[7 * 8 + 7] > 0.9f);
    epi_gray_free(&g);
    free(png);
}

void test_image_light_shape_on_alpha_has_contrast(void) {
    /* A white logo on a transparent background (RGB white everywhere) must not vanish. */
    unsigned char rgba[8 * 8 * 4];
    memset(rgba, 255, sizeof rgba);
    for (int i = 0; i < 64; ++i) {
        rgba[i * 4 + 3] = 0;
    }
    for (int y = 2; y < 6; ++y) {
        for (int x = 2; x < 6; ++x) {
            rgba[(y * 8 + x) * 4 + 3] = 255;
        }
    }
    int len = 0;
    unsigned char *png = fx_png_rgba(8, 8, rgba, &len);
    EpiGray g;
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_image_from_memory(png, (size_t)len, 512, &g));
    TEST_ASSERT_TRUE(fabsf(g.px[3 * 8 + 3] - g.px[0]) > 0.8f);
    epi_gray_free(&g);
    free(png);
}

void test_drop_temp_path_only_under_filedrop(void) {
    TEST_ASSERT_TRUE(epi_drop_path_is_temp("/tmp/filedrop/0/logo.png"));
    TEST_ASSERT_FALSE(epi_drop_path_is_temp("/home/someone/Pictures/me.jpg"));
    TEST_ASSERT_FALSE(epi_drop_path_is_temp("/tmp/filedrop"));
    TEST_ASSERT_FALSE(epi_drop_path_is_temp("/tmp/filedrop/../etc/x"));
    TEST_ASSERT_FALSE(epi_drop_path_is_temp(NULL));
}

void test_url_is_fetchable(void) {
    TEST_ASSERT_TRUE(epi_url_is_fetchable("https://x/a.png"));
    TEST_ASSERT_TRUE(epi_url_is_fetchable(" http://x/a.jpg\n"));
    TEST_ASSERT_TRUE(epi_url_is_fetchable("HTTPS://X/A.PNG"));
    TEST_ASSERT_TRUE(epi_url_is_fetchable("data:image/png;base64,AAAA"));
    TEST_ASSERT_FALSE(epi_url_is_fetchable("hello"));
    TEST_ASSERT_FALSE(epi_url_is_fetchable("javascript:alert(1)"));
    TEST_ASSERT_FALSE(epi_url_is_fetchable("data:text/html,x"));
    TEST_ASSERT_FALSE(epi_url_is_fetchable(""));
    TEST_ASSERT_FALSE(epi_url_is_fetchable(NULL));
    TEST_ASSERT_FALSE(epi_url_is_fetchable("https://a.png\nhttps://b.png")); /* one URL only */
}

void test_fetch_size_ok(void) {
    TEST_ASSERT_FALSE(epi_fetch_size_ok(0));
    TEST_ASSERT_TRUE(epi_fetch_size_ok(1));
    TEST_ASSERT_TRUE(epi_fetch_size_ok((size_t)64 * 1024 * 1024));
    TEST_ASSERT_FALSE(epi_fetch_size_ok((size_t)64 * 1024 * 1024 + 1));
}

void test_load_file_respects_byte_limit(void) {
    int len = 0;
    unsigned char *png = fx_png_solid(16, 16, 0, 0, 0, &len);
    char path[] = "/tmp/epi_limit_XXXXXX";
    const int fd = mkstemp(path);
    TEST_ASSERT_TRUE(fd >= 0);
    TEST_ASSERT_EQUAL_INT(len, (int)write(fd, png, (size_t)len));
    close(fd);
    EpiGray g;
    TEST_ASSERT_EQUAL_INT(EPI_ERR_DECODE, epi_image_load_file_limit(path, 512, (size_t)len - 1, &g));
    TEST_ASSERT_NULL(g.px);
    TEST_ASSERT_EQUAL_INT(EPI_OK, epi_image_load_file_limit(path, 512, (size_t)len, &g));
    epi_gray_free(&g);
    unlink(path);
    free(png);
}

void test_fetch_too_big(void) {
    TEST_ASSERT_FALSE(epi_fetch_too_big(0, 0));                       /* size unknown, nothing yet */
    TEST_ASSERT_FALSE(epi_fetch_too_big(EPI_MAX_FETCH_BYTES, 1000));
    TEST_ASSERT_TRUE(epi_fetch_too_big(EPI_MAX_FETCH_BYTES + 1, 0));  /* announced size too big */
    TEST_ASSERT_TRUE(epi_fetch_too_big(0, EPI_MAX_FETCH_BYTES + 1));  /* streamed past the cap */
}

void test_load_error_messages(void) {
    TEST_ASSERT_EQUAL_STRING("No edges found, try more Detail", epi_load_error_message(EPI_ERR_NO_EDGES, false));
    TEST_ASSERT_EQUAL_STRING("Couldn't read that image", epi_load_error_message(EPI_ERR_DECODE, false));
    /* A dragged link that loads but isn't an image: tell them what to do instead. */
    TEST_ASSERT_EQUAL_STRING(EPI_MSG_BLOCKED_DRAG, epi_load_error_message(EPI_ERR_DECODE, true));
    TEST_ASSERT_EQUAL_STRING("No edges found, try more Detail", epi_load_error_message(EPI_ERR_NO_EDGES, true));
}
