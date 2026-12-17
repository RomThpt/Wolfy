#pragma once

#include <cstdio>
#include "Nearby.h"
#ifdef ARDUINO
#include <esp_random.h>
#include <host/ble_hs.h>
#endif

namespace wolfy {

// Call only after NimBLE host sync. Never fall back to the board address.
inline bool advertiseBeacon(Nearby::BeaconName& name, ble_gap_event_fn* callback, void* context) {
    ble_addr_t address{};
    if (ble_hs_id_gen_rnd(1, &address) || (address.val[5] & 0xc0) ||
        ble_hs_id_set_rnd(address.val)) return false;

    uint8_t bytes[3];
    esp_fill_random(bytes, sizeof bytes);
    std::snprintf(name, sizeof name, "Wolfy-%02X%02X%02X",
                  unsigned(bytes[0]), unsigned(bytes[1]), unsigned(bytes[2]));
    ble_hs_adv_fields fields{};
    fields.flags = BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = reinterpret_cast<const uint8_t*>(name);
    fields.name_len = sizeof name - 1;
    fields.name_is_complete = 1;
    ble_gap_adv_params params{};
    params.conn_mode = BLE_GAP_CONN_MODE_NON;
    params.disc_mode = BLE_GAP_DISC_MODE_NON;
    return ble_gap_adv_set_fields(&fields) == 0 &&
           ble_gap_adv_start(BLE_OWN_ADDR_RANDOM, nullptr, Nearby::limitMs,
                             &params, callback, context) == 0;
}

} // namespace wolfy
