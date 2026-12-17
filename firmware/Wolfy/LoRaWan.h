#pragma once

#include <cstring>
#include <stdint.h>

namespace wolfy {

enum class WanResult { Pending, Joined, Sent, Failed, Storage };

struct WanPayload {
    uint8_t bytes[2]{};

    bool encode(int percent) {
        if (percent < 0 || percent > 100) return false;
        bytes[0] = 1;
        bytes[1] = uint8_t(percent);
        return true;
    }
};

// Provisioned separately on the owner's board. All integers use big endian.
struct WanProfile {
    uint8_t bytes[35]{};

    ~WanProfile() {
        for (volatile uint8_t& b : bytes) b = 0;
    }

    uint64_t joinEui() const { return eui(bytes + 3); }
    uint64_t devEui() const { return eui(bytes + 11); }
    const uint8_t* key() const { return bytes + 19; }

    bool valid() const {
        if (std::memcmp(bytes, "EU1", 3) || !devEui() || devEui() == UINT64_MAX) return false;
        bool zero = true, erased = true;
        for (int i = 0; i < 16; ++i) {
            if (key()[i]) zero = false;
            if (key()[i] != 0xff) erased = false;
        }
        return !zero && !erased;
    }

private:
    static uint64_t eui(const uint8_t* p) {
        uint64_t n = 0;
        for (int i = 0; i < 8; ++i) n = (n << 8) | p[i];
        return n;
    }
};

// One NVS blob binds both counters to a single DevEUI. Never initialize
// absent storage in firmware. A failed join may consume a nonce.
class WanCounters {
public:
    uint16_t next() const { return uint16_t(data_[8] << 8) | data_[9]; }
    uint32_t lastJoin() const { return (data_[10] << 16) | (data_[11] << 8) | data_[12]; }

    template<class Store>
    bool load(Store& store, const WanProfile& profile) {
        return profile.valid() && read(store, data_) &&
               !std::memcmp(data_, profile.bytes + 11, 8) && next() != UINT16_MAX;
    }

    template<class Store>
    bool reserve(Store& store) {
        if (next() == UINT16_MAX) return false;
        const auto value = next() + 1;
        auto candidate = *this;
        candidate.data_[8] = uint8_t(value >> 8);
        candidate.data_[9] = uint8_t(value);
        return commit(store, candidate);
    }

    template<class Store>
    bool recordJoin(Store& store, uint32_t value) {
        if (value > 0xffffff) return false;
        auto candidate = *this;
        candidate.data_[10] = uint8_t(value >> 16);
        candidate.data_[11] = uint8_t(value >> 8);
        candidate.data_[12] = uint8_t(value);
        return commit(store, candidate);
    }

private:
    uint8_t data_[13]{};

    template<class Store>
    static bool read(Store& store, uint8_t* data) {
        return store.getBytesLength("counts") == sizeof data_ &&
               store.getBytes("counts", data, sizeof data_) == sizeof data_;
    }

    template<class Store>
    bool commit(Store& store, const WanCounters& candidate) {
        uint8_t check[sizeof data_];
        if (!read(store, check) || std::memcmp(check, data_, sizeof check) ||
            store.putBytes("counts", candidate.data_, sizeof check) != sizeof check ||
            !read(store, check) || std::memcmp(check, candidate.data_, sizeof check)) return false;
        *this = candidate;
        return true;
    }
};

} // namespace wolfy
