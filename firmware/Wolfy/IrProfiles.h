#pragma once

#include <stddef.h>
#include <stdint.h>

namespace wolfy {

// All strings and captures must have static storage. Durations are in us.
struct IrPulse {
    uint16_t mark;
    uint16_t space;
};

class IrFrame {
public:
    static constexpr size_t capacity = 256;
    constexpr IrFrame() = default;
    template<size_t N>
    constexpr IrFrame(const IrPulse (&pulses)[N]) : pulses_(pulses), count_(N) {}

    constexpr size_t size() const { return count_; }
    constexpr IrPulse operator[](size_t i) const { return pulses_[i]; }

    constexpr bool valid() const {
        if (count_ < 2 || count_ > capacity) return false;
        uint32_t total = 0;
        for (size_t i = 0; i < count_; ++i) {
            const auto p = pulses_[i];
            if (!p.mark || p.mark > 10000 || !p.space || p.space > 32767) return false;
            total += p.mark + p.space;
        }
        return total <= 250000;
    }

    constexpr bool sameSignal(IrFrame other) const {
        if (count_ != other.count_) return false;
        for (size_t i = 0; i < count_; ++i) {
            if (pulses_[i].mark != other[i].mark) return false;
            // A different trailing silence does not make a new command.
            if (i + 1 < count_ && pulses_[i].space != other[i].space) return false;
        }
        return true;
    }

private:
    const IrPulse* pulses_ = nullptr;
    size_t count_ = 0;
};

struct NecTv {
    const char* model = "";
    // Standard NEC only. Zero is valid, 256 means missing.
    uint16_t address = 256;
    uint16_t power = 256, mute = 256, volumeDown = 256, volumeUp = 256;
    bool verified = false;

    constexpr bool ready() const {
        if (!verified || !model || !*model || address > 255) return false;
        const uint16_t codes[]{power, mute, volumeDown, volumeUp};
        for (size_t i = 0; i < 4; ++i) {
            if (codes[i] > 255) return false;
            for (size_t j = 0; j < i; ++j)
                if (codes[i] == codes[j]) return false;
        }
        return true;
    }
};

struct ClimateProfile {
    const char* model = "";
    IrFrame off, fanOnly, cool22, cool24;
    bool verified = false;

    constexpr bool ready() const {
        if (!verified || !model || !*model) return false;
        const IrFrame commands[]{off, fanOnly, cool22, cool24};
        for (size_t i = 0; i < 4; ++i) {
            if (!commands[i].valid()) return false;
            for (size_t j = 0; j < i; ++j)
                if (commands[i].sameSignal(commands[j])) return false;
        }
        return true;
    }
};

// Provision only after independent verification. See docs/ir.md.
inline constexpr NecTv tvProfile{};
inline constexpr ClimateProfile climateProfile{};
static_assert(!tvProfile.verified || tvProfile.ready());
static_assert(!climateProfile.verified || climateProfile.ready());

} // namespace wolfy
