#include <cassert>
#include <cstdint>
#include <cstring>

// Fake the boundary with NimBLE. No GAP battery service or scan API.
using ble_gap_event_fn = int(void*, void*);
struct ble_addr_t { uint8_t val[6]; };
struct ble_hs_adv_fields {
    uint8_t flags;
    const uint8_t* name;
    int name_len, name_is_complete;
};
struct ble_gap_adv_params { int conn_mode, disc_mode; };
constexpr int BLE_HS_ADV_F_BREDR_UNSUP = 4;
constexpr int BLE_GAP_CONN_MODE_NON = 5, BLE_GAP_DISC_MODE_NON = 6;
constexpr int BLE_OWN_ADDR_RANDOM = 7;

int fail = 0, started = 0, generation = 0;
int ble_hs_id_gen_rnd(int nrpa, ble_addr_t* address) {
    assert(nrpa == 1);
    address->val[0] = ++generation;
    if (fail == 2) address->val[5] = 0xc0; // Static address must be rejected.
    return fail == 1;
}
int ble_hs_id_set_rnd(const uint8_t* bytes) {
    assert(bytes[0] == generation && !bytes[5]);
    return fail == 3;
}
void esp_fill_random(void* out, size_t count) {
    assert(count == 3);
    std::memset(out, generation + 10, count);
}
int ble_gap_adv_set_fields(ble_hs_adv_fields* fields) {
    assert(fields->flags == BLE_HS_ADV_F_BREDR_UNSUP && fields->name_is_complete);
    assert(fields->name_len == 12 && !std::memcmp(fields->name, "Wolfy-", 6));
    return fail == 4;
}
int ble_gap_adv_start(int type, void* peer, int duration, ble_gap_adv_params* params,
                      ble_gap_event_fn*, void*) {
    assert(type == BLE_OWN_ADDR_RANDOM && !peer && duration == 120000);
    assert(params->conn_mode == BLE_GAP_CONN_MODE_NON && params->disc_mode == BLE_GAP_DISC_MODE_NON);
    if (fail == 5) return 1;
    ++started;
    return 0;
}

#include "NearbyBeacon.h"

int main() {
    wolfy::Nearby::BeaconName name{};
    for (fail = 1; fail <= 5; ++fail)
        assert(!wolfy::advertiseBeacon(name, nullptr, nullptr));
    assert(!started);
    fail = 0;
    assert(wolfy::advertiseBeacon(name, nullptr, nullptr) && !std::strcmp(name, "Wolfy-101010"));
    assert(wolfy::advertiseBeacon(name, nullptr, nullptr) && !std::strcmp(name, "Wolfy-111111"));
    assert(generation == 7 && started == 2);
}
