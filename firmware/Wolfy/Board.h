#pragma once

#include <stddef.h>
#include "Navigation.h"

namespace wolfy {

// Wire's repeated start holds the bus until requestFrom. End a failed
// register selection with STOP to avoid holding up unrelated peripherals.
template<class Bus>
class Registers {
public:
    explicit Registers(Bus& bus) : bus_(bus) {}

    bool read(uint8_t address, uint8_t reg, uint8_t* bytes, size_t count) {
        bus_.beginTransmission(address);
        const bool selected = bus_.write(reg) == 1;
        if (bus_.endTransmission(!selected) != 0 || !selected ||
            bus_.requestFrom(address, count) != count) return false;
        for (size_t i = 0; i < count; ++i) {
            const int value = bus_.read();
            if (value < 0) return false;
            bytes[i] = uint8_t(value);
        }
        return true;
    }

    bool write(uint8_t address, uint8_t reg, const uint8_t* bytes, size_t count) {
        bus_.beginTransmission(address);
        const bool queued = bus_.write(reg) == 1 && bus_.write(bytes, count) == count;
        return bus_.endTransmission(true) == 0 && queued;
    }

private:
    Bus& bus_;
};

class Controls {
public:
    // A timer wake reboots the sketch. Consume inputs held across that
    // restart, including raw keys that have not yet passed debounce.
    void waitForNeutral() {
        waitForLift_ = waitForRelease_ = true;
        candidate_ = 0xff;
    }

    template<class Regs>
    Input poll(uint32_t now, Regs& regs) {
        Input input;
        readTouch(regs, input);
        // Navigation ignores contacts after a failed transfer until neutral.
        // An ignored contact must not block keys if the controller stays stuck.
        if (!input.touchAvailable) waitForLift_ = true;
        else if (!input.touch) waitForLift_ = false;
        const bool contact = input.touch && !waitForLift_;
        if (waitForLift_) input.touch = false;
        const bool overlapping = contact || previousTouch_;
        previousTouch_ = contact;
        // PI4IOE5V6408 input port, active-low KEY1 and KEY2 on bits 0 and 1.
        uint8_t port;
        if (regs.read(0x43, 0x0F, &port, 1)) {
            const uint8_t down = ~port & 3;
            if (down && overlapping) {
                // Include the touch release poll. A raw press could otherwise
                // finish debouncing after a tap opens a different screen.
                input.key1 = input.key2 = true;
                held_ = 0;
                waitForRelease_ = true;
                candidate_ = down;
                return input;
            }
            if (down != candidate_) {
                candidate_ = down;
                since_ = now;
            }
            if (now - since_ >= 20) {
                if (!down) waitForRelease_ = false;
                if (!waitForRelease_) held_ = down;
            }
            input.key1 = held_ & 1;
            input.key2 = held_ & 2;
            input.key2Pending = !waitForRelease_ && !input.key2 && (down & 2);
        } else {
            // Navigation cancels a chord. Never synthesize a KEY2 release
            // on a failed transfer. Keep touch usable during a key outage.
            input.key1 = input.key2 = held_ != 0;
            held_ = 0;
            candidate_ = 0xFF;
            waitForRelease_ = true;
        }
        return input;
    }

private:
    template<class Regs>
    static void readTouch(Regs& regs, Input& input) {
        // Snapshot FT6336 count and first contact in the same transaction.
        uint8_t data[5];
        input.touchAvailable = regs.read(0x38, 0x02, data, sizeof(data));
        if (!input.touchAvailable || data[0] == 0) return;
        const int x = ((data[1] & 15) << 8) | data[2];
        const int y = ((data[3] & 15) << 8) | data[4];
        if (data[0] != 1 || x >= 135 || y >= 240) {
            input.touchAvailable = false;
            return;
        }
        // Portrait coordinates to display rotation 1.
        input.touch = true;
        input.x = y;
        input.y = 134 - x;
    }

    uint32_t since_ = 0;
    uint8_t candidate_ = 0;
    uint8_t held_ = 0;
    bool waitForRelease_ = false;
    bool waitForLift_ = false;
    bool previousTouch_ = false;
};

} // namespace wolfy
