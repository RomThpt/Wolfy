#pragma once

#include <stdint.h>

namespace wolfy {

// Summary of the entire session, independent of graph rollover.
struct PulseStats {
    int count = 0;
    int minimum = 0;
    int maximum = 0;
    int sum = 0;

    // All readings are non-positive. Round half steps away from zero.
    int mean() const { return count ? (sum - count / 2) / count : 0; }

    void add(int dbm) {
        if (!count || dbm < minimum) minimum = dbm;
        if (!count || dbm > maximum) maximum = dbm;
        sum += dbm;
        ++count;
    }
};

// Session-local energy readings. Index zero is always the most recent.
class Pulse {
public:
    static constexpr int capacity = 50;
    static constexpr int peakCapacity = 3;

    struct Sample {
        int8_t dbm;
        bool peak;
        int strength() const { return dbm < -120 ? 0 : dbm > -40 ? 80 : dbm + 120; }
    };

    const PulseStats& stats() const { return stats_; }
    int count() const { return count_; }
    Sample sample(int age) const { return samples_[(head_ + age) % capacity]; }
    int peakCount() const { return peakCount_; }
    int peak(int age) const { return peaks_[age]; }
    bool alert() const { return alert_; }

    void push(uint32_t now, int dbm) {
        // GetRssiInst reports 0 to -128 dBm in whole dBm after rounding.
        const int8_t value = dbm < -128 ? -128 : dbm > 0 ? 0 : dbm;
        stats_.add(value);
        const bool high = recordPeak(value);
        if (high) peakAt_ = now;
        alert_ = peakCount_ && now - peakAt_ < 500;
        head_ = (head_ + capacity - 1) % capacity;
        samples_[head_] = {value, high};
        if (count_ < capacity) ++count_;
    }

    // Poll independently of the 250 ms sample clock. Latch pitch for one
    // short beep and skip missed beats if the main loop stalls.
    uint16_t toneHz(uint32_t now) {
        if (!count_) return 0;
        const int strength = sample(0).strength();
        const uint32_t interval = 1000 - 10 * strength;
        if (!pitch_ || now - beepAt_ >= interval) {
            beepAt_ = now;
            pitch_ = 800 + 25 * strength;
        }
        return now - beepAt_ < 35 ? pitch_ : 0;
    }

private:
    bool recordPeak(int dbm) {
        // Compare with the previous second. Hysteresis keeps a sustained
        // rise in one entry while the baseline catches up.
        if (count_ < 4) return false;
        int rise = 4 * dbm;
        for (int i = 0; i < 4; ++i) rise -= sample(i).dbm;
        if (inPeak_) {
            if (rise <= 4 * 5) inPeak_ = false;
            if (dbm <= peaks_[0]) return false;
        } else {
            if (rise < 4 * 10) return false;
            inPeak_ = true;
            if (peakCount_ < peakCapacity) ++peakCount_;
            for (int i = peakCount_ - 1; i > 0; --i) peaks_[i] = peaks_[i - 1];
        }
        peaks_[0] = dbm;
        return true;
    }

    PulseStats stats_;
    Sample samples_[capacity]{};
    int head_ = 0, count_ = 0;
    int8_t peaks_[peakCapacity]{};
    int peakCount_ = 0;
    bool inPeak_ = false, alert_ = false;
    uint32_t peakAt_ = 0, beepAt_ = 0;
    uint16_t pitch_ = 0;
};

} // namespace wolfy
