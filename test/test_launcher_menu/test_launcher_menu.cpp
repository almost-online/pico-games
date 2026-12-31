#include <unity.h>

#include "launcher_menu_logic.h"

using namespace LauncherMenu;

void setUp() {}
void tearDown() {}

void test_selection_wraps_in_both_directions() {
    TEST_ASSERT_EQUAL_UINT8(1, advanceSelection(0, 6, true));
    TEST_ASSERT_EQUAL_UINT8(0, advanceSelection(5, 6, true));
    TEST_ASSERT_EQUAL_UINT8(5, advanceSelection(0, 6, false));
    TEST_ASSERT_EQUAL_UINT8(0, advanceSelection(1, 6, false));
    TEST_ASSERT_EQUAL_UINT8(0, advanceSelection(0, 0, true));
}

void test_four_item_window_scrolls_at_edges_and_wraps_to_start() {
    uint8_t selected = 0;
    uint8_t first = 0;
    for (uint8_t expected = 1; expected <= 5; ++expected) {
        selected = advanceSelection(selected, 6, true);
        first = firstVisibleForSelection(selected, first, 6,
                                        VISIBLE_ITEM_COUNT, false);
        TEST_ASSERT_TRUE((selected + 6 - first) % 6 < VISIBLE_ITEM_COUNT);
    }
    TEST_ASSERT_EQUAL_UINT8(2, first);
    selected = advanceSelection(selected, 6, true);
    first = firstVisibleForSelection(selected, first, 6, VISIBLE_ITEM_COUNT, false);
    TEST_ASSERT_EQUAL_UINT8(0, selected);
    TEST_ASSERT_EQUAL_UINT8(3, first);
    TEST_ASSERT_EQUAL_UINT8(3, visibleItemAt(first, 0, 6));
    TEST_ASSERT_EQUAL_UINT8(0, visibleItemAt(first, 3, 6));
}

void test_upward_wrap_scrolls_from_first_item_to_last() {
    uint8_t selected = advanceSelection(0, 6, false);
    const uint8_t first = firstVisibleForSelection(
        selected, 0, 6, VISIBLE_ITEM_COUNT, true);
    TEST_ASSERT_EQUAL_UINT8(5, first);
    TEST_ASSERT_EQUAL_UINT8(5, visibleItemAt(first, 0, 6));
    TEST_ASSERT_EQUAL_UINT8(2, visibleItemAt(first, 3, 6));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_selection_wraps_in_both_directions);
    RUN_TEST(test_four_item_window_scrolls_at_edges_and_wraps_to_start);
    RUN_TEST(test_upward_wrap_scrolls_from_first_item_to_last);
    return UNITY_END();
}