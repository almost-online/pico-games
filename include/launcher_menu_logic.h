#pragma once

#include <stdint.h>

namespace LauncherMenu {

constexpr uint8_t VISIBLE_ITEM_COUNT = 4;

inline uint8_t advanceSelection(uint8_t selected, uint8_t itemCount,
                                bool movingDown) {
    if (itemCount == 0) {
        return 0;
    }
    return movingDown ? static_cast<uint8_t>((selected + 1) % itemCount)
                      : static_cast<uint8_t>((selected + itemCount - 1) % itemCount);
}

inline uint8_t firstVisibleForSelection(uint8_t selected, uint8_t firstVisible,
                                        uint8_t itemCount, uint8_t visibleCount,
                                        bool movingUp) {
    if (itemCount == 0 || visibleCount == 0 || visibleCount >= itemCount) {
        return 0;
    }
    const uint8_t offset = static_cast<uint8_t>(
        (selected + itemCount - firstVisible) % itemCount);
    if (offset < visibleCount) {
        return firstVisible;
    }
    return movingUp
        ? selected
        : static_cast<uint8_t>((selected + itemCount - (visibleCount - 1)) % itemCount);
}

inline uint8_t visibleItemAt(uint8_t firstVisible, uint8_t slot,
                             uint8_t itemCount) {
    return itemCount == 0 ? 0
                          : static_cast<uint8_t>((firstVisible + slot) % itemCount);
}

}  // namespace LauncherMenu