#include <cassert>
#include <cstring>
#include "RadioPolicy.h"

using namespace wolfy;

struct Store {
    uint8_t bytes[8]{};
    bool exists = false, writeError = false, readError = false;
    unsigned writes = 0;

    bool isKey(const char*) const { return exists; }
    size_t getBytes(const char*, void* value, size_t count) const {
        if (readError || !exists || count != sizeof bytes) return 0;
        std::memcpy(value, bytes, count);
        return count;
    }
    size_t putBytes(const char*, const void* value, size_t count) {
        ++writes;
        if (writeError || count != sizeof bytes) return 0;
        exists = true;
        std::memcpy(bytes, value, count);
        return count;
    }
};

int main() {
    static_assert(RadioConfig{}.valid());
    static_assert(!RadioConfig{2, 1, 7, 0}.valid());
    static_assert(!RadioConfig{1, 2, 7, 0}.valid());
    static_assert(!RadioConfig{1, 1, 10, 0}.valid());
    static_assert(!RadioConfig{1, 1, 7, 2}.valid());

    RadioConsent consent;
    assert(!consent.arm() && !consent.confirm(false));
    assert(consent.confirm(true) && !consent.armed());
    assert(consent.arm() && consent.armed());
    assert(!consent.arm() && consent.antenna());
    assert(consent.arm() && !consent.confirm(true) && !consent.armed());
    assert(!RadioConsent{}.armed());

    constexpr auto slot = RadioAirtime::interval;
    Store store;
    RadioAirtime budget;
    assert(budget.load(store) && !budget.used(0));
    assert(!budget.reserve(store, 0, 0));
    assert(!budget.reserve(store, 0, RadioAirtime::limit + 1));
    assert(budget.reserve(store, 0, 20000));
    // The projected end crosses into slot six. This must preserve slot zero.
    assert(budget.reserve(store, 6 * slot - 1, 16000));
    assert(budget.used(6 * slot - 1) == RadioAirtime::limit);
    assert(!budget.reserve(store, 6 * slot, 1) && store.writes == 2);

    // A reboot re-ages all stored attempts together. An app restart or change
    // of modem shares the same budget, and no refund depends on send results.
    RadioAirtime reboot;
    assert(reboot.load(store) && reboot.used(0) == RadioAirtime::limit);
    assert(!reboot.reserve(store, 6 * slot, 1));
    assert(!reboot.used(7 * slot));
    assert(budget.used(7 * slot) == 16000);
    assert(budget.reserve(store, 8 * slot, 20000));
    assert(budget.used(12 * slot) == RadioAirtime::limit);
    assert(budget.used(13 * slot) == 20000);
    assert(!budget.used(15 * slot));

    store.writeError = true;
    assert(!budget.reserve(store, 15 * slot, 1) && !budget.used(15 * slot));
    store.writeError = false;
    store.readError = true;
    assert(!budget.reserve(store, 15 * slot, 1) && !budget.used(15 * slot));
    assert(!reboot.load(store));
    store.readError = false;
    RadioAirtime interrupted;
    assert(interrupted.load(store) && interrupted.used(0) == 1);
    store.bytes[0] ^= 0x80;
    assert(!reboot.load(store));
}
