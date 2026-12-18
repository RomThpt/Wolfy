#pragma once

#include <cstddef>
#include <cstdint>

namespace wolfy {

struct RadioConfig {
    uint8_t version = 1, france = 0, spreadingFactor = 7, slowFsk = 0;

    constexpr bool valid() const {
        return version == 1 && france <= 1 && spreadingFactor >= 7 && spreadingFactor <= 9 && slowFsk <= 1;
    }

    static constexpr float frequency = 868.3f;
    static constexpr int8_t power = 0;
    constexpr int bitRate() const { return slowFsk ? 25 : 50; }
    constexpr float deviation() const { return slowFsk ? 12.5f : 25.0f; }
};
static_assert(sizeof(RadioConfig) == 4);

class RadioConsent {
public:
    bool antenna() const { return antenna_; }
    bool armed() const { return antenna_ && armed_; }
    bool confirm(bool france) {
        armed_ = false;
        return antenna_ = france && !antenna_;
    }
    bool arm() { return armed_ = antenna_ && !armed_; }

private:
    bool antenna_ = false, armed_ = false;
};

// Keep six completed ten-minute intervals and the current one. Charge at
// the estimated end of the transmission, with a guard for the launch.
class RadioAirtime {
public:
    static constexpr uint32_t limit = 36000;
    static constexpr uint32_t interval = 600000;

    template<class Store>
    bool load(Store& store) {
        if (!store.isKey(key)) return true;
        Record record{};
        if (store.getBytes(key, &record, sizeof record) != sizeof record ||
            record.total > limit || record.check != ~record.total) return false;
        buckets_[0].used = record.total;
        return true;
    }

    uint32_t used(uint64_t now) const {
        const uint64_t slot = now / interval;
        uint32_t total = 0;
        for (const auto& bucket : buckets_)
            if (bucket.slot + count > slot) total += bucket.used;
        return total;
    }

    template<class Store>
    bool reserve(Store& store, uint64_t now, uint32_t airtime) {
        if (!airtime || airtime > limit) return false;
        const uint32_t total = used(now) + airtime;
        if (total > limit) return false;
        // Write and verify before allowing a physical transmission. A failed
        // write faults the runtime policy, even if the previous record survives.
        const Record record{total, ~total};
        Record readback{};
        if (store.putBytes(key, &record, sizeof record) != sizeof record ||
            store.getBytes(key, &readback, sizeof readback) != sizeof readback ||
            readback.total != record.total || readback.check != record.check) return false;

        const uint64_t slot = (now + airtime + 1000) / interval;
        auto& bucket = buckets_[slot % (count + 1)];
        bucket = {slot, airtime + (bucket.slot == slot ? bucket.used : 0)};
        return true;
    }

private:
    struct Record { uint32_t total, check; };
    struct Bucket { uint64_t slot = 0; uint32_t used = 0; };
    // One additional slot accommodates a reservation charged just past the
    // next boundary without overwriting a bucket still counted by used().
    static constexpr int count = 7;
    Bucket buckets_[count + 1]{};
    static constexpr auto key = "airtime1";
};

} // namespace wolfy
