#include "unity.h"

#include "core/controls.h"

void test_circles_slider_roundtrip(void) {
    TEST_ASSERT_EQUAL_INT(1, epi_circles_from_slider(0.0f));
    TEST_ASSERT_EQUAL_INT(1024, epi_circles_from_slider(1.0f));
    TEST_ASSERT_EQUAL_INT(1, epi_circles_from_slider(-3.0f));
    TEST_ASSERT_EQUAL_INT(1024, epi_circles_from_slider(7.0f));
    TEST_ASSERT_EQUAL_INT(128, epi_circles_from_slider(epi_slider_from_circles(128)));
    TEST_ASSERT_EQUAL_INT(100, epi_circles_from_slider(epi_slider_from_circles(100)));
    TEST_ASSERT_EQUAL_INT(8, EPI_CIRCLE_PRESETS[0]);
    TEST_ASSERT_EQUAL_INT(1024, EPI_CIRCLE_PRESETS[EPI_CIRCLE_PRESET_COUNT - 1]);
}

void test_circles_clamp(void) {
    TEST_ASSERT_EQUAL_INT(40, epi_circles_clamp(128, 40));
    TEST_ASSERT_EQUAL_INT(8, epi_circles_clamp(8, 4096));
    TEST_ASSERT_EQUAL_INT(0, epi_circles_clamp(5, 0));
    TEST_ASSERT_EQUAL_INT(0, epi_circles_clamp(-4, 10));
}

void test_phase_wraps(void) {
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.05f, epi_phase_advance(0.95f, 1.0f, 10.0f, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.95f, epi_phase_advance(0.95f, 1.0f, 10.0f, 0.0f));
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.5f, epi_phase_advance(0.0f, 25.0f, 10.0f, 1.0f));
    const float t = epi_phase_advance(0.1f, 1.0f, 10.0f, -1.0f);
    TEST_ASSERT_TRUE(t >= 0.0f && t < 1.0f);
}

void test_load_generation_discards_stale(void) {
    EpiLoadGen g = {0};
    const unsigned first = epi_load_next(&g);
    TEST_ASSERT_TRUE(epi_load_current(&g, first));
    const unsigned second = epi_load_next(&g);
    TEST_ASSERT_FALSE(epi_load_current(&g, first));
    TEST_ASSERT_TRUE(epi_load_current(&g, second));
}
