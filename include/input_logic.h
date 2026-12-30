#pragma once

#include <stdint.h>

namespace InputLogic {

constexpr uint32_t NEUTRAL_INPUT_SETTLE_MS = 60;

class ReleaseGate {
public:
    void reset() {
        armed_ = false;
        neutralTiming_ = false;
        neutralStartedAt_ = 0;
    }

    bool update(bool inputsNeutral, uint32_t now) {
        if (armed_) {
            return true;
        }
        if (!inputsNeutral) {
            neutralTiming_ = false;
            return false;
        }
        if (!neutralTiming_) {
            neutralStartedAt_ = now;
            neutralTiming_ = true;
            return false;
        }
        if (now - neutralStartedAt_ < NEUTRAL_INPUT_SETTLE_MS) {
            return false;
        }
        armed_ = true;
        return true;
    }

private:
    uint32_t neutralStartedAt_ = 0;
    bool neutralTiming_ = false;
    bool armed_ = true;
};

}  // namespace InputLogic