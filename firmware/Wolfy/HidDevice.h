#pragma once

#include <atomic>
#include <Arduino.h>
#include <Preferences.h>
#include <esp32-hal-alloc-ble-mem.h>
#include <esp_random.h>
#include <nimble/nimble_port.h>
#include <host/ble_hs.h>
#include <host/ble_sm.h>
#include <services/gap/ble_svc_gap.h>
#include <services/gatt/ble_svc_gatt.h>
#include "HidApp.h"

extern "C" void ble_store_config_init(void);

namespace wolfy {

// One connection per session. Both apps expose the same report map so that
// hosts can safely cache the GATT database across changes of tool.
class HidDevice {
public:
    bool start(bool mouse) {
        if (initialized_ || nimble_port_init() != ESP_OK) return false;
        initialized_ = true;
        ended_ = subscribed_ = false;
        connection_ = BLE_HS_CONN_HANDLE_NONE;
        passkey_ = -1;
        mouse_ = mouse;
        saved_ = ble_hs_cfg;
        ble_hs_cfg.sm_io_cap = BLE_HS_IO_DISPLAY_ONLY;
        ble_hs_cfg.sm_mitm = ble_hs_cfg.sm_bonding = ble_hs_cfg.sm_sc = 1;
        ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC;
        ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
        ble_store_config_init();
        ble_svc_gap_init();
        ble_svc_gatt_init();
        if (ble_svc_gap_device_name_set(name) || ble_gatts_count_cfg(services_) ||
            ble_gatts_add_svcs(services_)) return false;

        auto run = [](void*) {
            nimble_port_run();
            vTaskDelete(nullptr);
        };
        host_ = xTaskCreate(run, "hid", NIMBLE_HS_STACK_SIZE, nullptr,
                            configMAX_PRIORITIES - 4, nullptr) == pdPASS;
        if (!host_) return false;
        const uint32_t since = millis();
        while (!ble_hs_synced() && millis() - since < 2000) delay(5);
        if (!ble_hs_synced() || !setAddress()) return false;
        ble_hs_adv_fields fields{};
        fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
        fields.uuids16 = &service_;
        fields.num_uuids16 = fields.uuids16_is_complete = 1;
        fields.appearance = 0x03c2; // Mouse
        fields.appearance_is_present = 1;
        fields.name = reinterpret_cast<const uint8_t*>(name);
        fields.name_len = sizeof(name) - 1;
        fields.name_is_complete = 1;
        ble_gap_adv_params params{};
        params.conn_mode = BLE_GAP_CONN_MODE_UND;
        params.disc_mode = BLE_GAP_DISC_MODE_GEN;
        return ble_gap_adv_set_fields(&fields) == 0 &&
               ble_gap_adv_start(BLE_OWN_ADDR_RANDOM, nullptr, MediaApp::limitMs,
                                 &params, gap, this) == 0;
    }

    bool stop() {
        ended_ = true;
        passkey_ = -1;
        if (host_) {
            if (nimble_port_stop()) return false;
            host_ = false;
        }
        if (initialized_) {
            if (nimble_port_deinit() != ESP_OK) return false;
            // Do not impose HID's pairing policy on Nearby.
            ble_hs_cfg = saved_;
            initialized_ = false;
        }
        return true;
    }

    int passkey() const { return passkey_; }

    uint16_t peer() const { return peer_; }

    HidLink link() {
        if (ended_ || !host_ || !ble_hs_synced()) return HidLink::Lost;
        const uint16_t handle = connection_;
        if (handle == BLE_HS_CONN_HANDLE_NONE) return HidLink::Waiting;
        ble_gap_conn_desc peer{};
        if (ble_gap_conn_find(handle, &peer)) return HidLink::Lost;
        const auto& security = peer.sec_state;
        if (!security.encrypted) return HidLink::Waiting;
        if (!security.authenticated) return HidLink::Lost;
        if (!security.bonded || !subscribed_) return HidLink::Waiting;
        peer_ = (peer.peer_id_addr.val[1] << 8) | peer.peer_id_addr.val[0];
        return HidLink::Ready;
    }

    bool mouse(int8_t x, int8_t y, uint8_t buttons) {
        const uint8_t data[]{buttons, uint8_t(x), uint8_t(y)};
        return mouse_ && notify(data, sizeof data);
    }

    bool media(uint8_t buttons) {
        return !mouse_ && notify(&buttons, 1);
    }

private:
    // A separate static random identity prevents collisions with Nearby's
    // public address and battery-only service cache.
    static bool setAddress() {
        Preferences prefs;
        if (!prefs.begin("wolfy", false)) return false;
        ble_addr_t addr{};
        const size_t size = sizeof addr.val;
        bool ok = prefs.getBytes("hidAddr", addr.val, size) == size;
        if (!ok) ok = !ble_hs_id_gen_rnd(0, &addr) && prefs.putBytes("hidAddr", addr.val, size) == size;
        prefs.end();
        return ok && !ble_hs_id_set_rnd(addr.val);
    }

    uint16_t report() const { return mouse_ ? mouseHandle_ : mediaHandle_; }

    bool notify(const uint8_t* bytes, uint16_t length) {
        if (link() != HidLink::Ready) return false;
        auto* packet = ble_hs_mbuf_from_flat(bytes, length);
        return packet && !ble_gatts_notify_custom(connection_, report(), packet);
    }

    static int gap(ble_gap_event* event, void* context) {
        auto& self = *static_cast<HidDevice*>(context);
        switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            if (event->connect.status) self.ended_ = true;
            else {
                self.connection_ = event->connect.conn_handle;
                const int rc = ble_gap_security_initiate(self.connection_);
                if (rc && rc != BLE_HS_EALREADY) self.ended_ = true;
            }
            break;
        case BLE_GAP_EVENT_PASSKEY_ACTION: {
            ble_sm_io input{};
            input.action = event->passkey.params.action;
            if (input.action != BLE_SM_IOACT_DISP) {
                self.ended_ = true;
                break;
            }
            input.passkey = esp_random() % 1000000;
            self.passkey_ = input.passkey;
            if (ble_sm_inject_io(event->passkey.conn_handle, &input)) self.ended_ = true;
            break;
        }
        case BLE_GAP_EVENT_ENC_CHANGE:
            self.passkey_ = -1;
            if (event->enc_change.status) self.ended_ = true;
            break;
        case BLE_GAP_EVENT_SUBSCRIBE:
            if (event->subscribe.attr_handle == self.report())
                self.subscribed_ = event->subscribe.cur_notify;
            break;
        case BLE_GAP_EVENT_DISCONNECT:
        case BLE_GAP_EVENT_ADV_COMPLETE:
            self.ended_ = true;
            break;
        }
        return 0;
    }

    // ID 1 is a two-button relative mouse, ID 2 has three consumer bits
    // (play/pause, volume down, volume up). No keyboard or output reports.
    static constexpr uint8_t reportMap[]{
        0x05,0x01, 0x09,0x02, 0xa1,0x01, 0x85,0x01, 0x09,0x01, 0xa1,0x00,
        0x05,0x09, 0x19,0x01, 0x29,0x02, 0x15,0x00, 0x25,0x01,
        0x75,0x01, 0x95,0x02, 0x81,0x02, 0x75,0x06, 0x95,0x01, 0x81,0x03,
        0x05,0x01, 0x09,0x30, 0x09,0x31, 0x15,0x81, 0x25,0x7f,
        0x75,0x08, 0x95,0x02, 0x81,0x06, 0xc0, 0xc0,
        0x05,0x0c, 0x09,0x01, 0xa1,0x01, 0x85,0x02, 0x09,0xcd, 0x09,0xea, 0x09,0xe9,
        0x15,0x00, 0x25,0x01, 0x75,0x01, 0x95,0x03, 0x81,0x02,
        0x75,0x05, 0x95,0x01, 0x81,0x03, 0xc0
    };

    static int access(uint16_t, uint16_t handle, ble_gatt_access_ctxt* ctxt, void* arg) {
        auto& self = *static_cast<HidDevice*>(arg);
        auto append = [&](const uint8_t* data, int length) {
            return os_mbuf_append(ctxt->om, data, length) ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;
        };
        if (ctxt->op == BLE_GATT_ACCESS_OP_READ_DSC) {
            const uint8_t reference[]{uint8_t(ctxt->dsc == self.mouseRef_ ? 1 : 2), 1};
            return append(reference, 2);
        }
        if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
            uint8_t command;
            if (OS_MBUF_PKTLEN(ctxt->om) != 1 || os_mbuf_copydata(ctxt->om, 0, 1, &command))
                return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            if (command == 0) self.ended_ = true; // Host suspend ends input.
            return 0;
        }
        if (ctxt->chr->uuid == &self.map_.u) return append(reportMap, sizeof reportMap);
        if (ctxt->chr->uuid == &self.info_.u) {
            const uint8_t version[]{0x11, 0x01, 0, 2};
            return append(version, 4);
        }
        const uint8_t neutral[3]{};
        return append(neutral, handle == self.mouseHandle_ ? 3 : 1);
    }

    static constexpr char name[] = "Wolfy HID";
    static constexpr auto read = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC | BLE_GATT_CHR_F_READ_AUTHEN;
    static constexpr auto write = BLE_GATT_CHR_F_WRITE_NO_RSP | BLE_GATT_CHR_F_WRITE_ENC |
                                  BLE_GATT_CHR_F_WRITE_AUTHEN;
    static constexpr auto input = read | BLE_GATT_CHR_F_NOTIFY;
    static constexpr auto descriptorRead = BLE_ATT_F_READ | BLE_ATT_F_READ_ENC | BLE_ATT_F_READ_AUTHEN;
    ble_uuid16_t service_ = BLE_UUID16_INIT(0x1812);
    ble_uuid16_t info_ = BLE_UUID16_INIT(0x2a4a);
    ble_uuid16_t map_ = BLE_UUID16_INIT(0x2a4b);
    ble_uuid16_t control_ = BLE_UUID16_INIT(0x2a4c);
    ble_uuid16_t report_ = BLE_UUID16_INIT(0x2a4d);
    ble_uuid16_t reference_ = BLE_UUID16_INIT(0x2908);
    uint16_t mouseHandle_ = 0, mediaHandle_ = 0, peer_ = 0;
    ble_gatt_dsc_def mouseRef_[2]{{&reference_.u, descriptorRead, 0, access, this}, {}};
    ble_gatt_dsc_def mediaRef_[2]{{&reference_.u, descriptorRead, 0, access, this}, {}};
    ble_gatt_chr_def characteristics_[6]{
        {&info_.u, access, this, nullptr, read, 0, nullptr, nullptr},
        {&map_.u, access, this, nullptr, read, 0, nullptr, nullptr},
        {&control_.u, access, this, nullptr, write, 0, nullptr, nullptr},
        {&report_.u, access, this, mouseRef_, input, 0, &mouseHandle_, nullptr},
        {&report_.u, access, this, mediaRef_, input, 0, &mediaHandle_, nullptr}, {}
    };
    ble_gatt_svc_def services_[2]{{BLE_GATT_SVC_TYPE_PRIMARY, &service_.u, nullptr, characteristics_}, {}};

    struct ble_hs_cfg saved_{};
    std::atomic<uint16_t> connection_{BLE_HS_CONN_HANDLE_NONE};
    std::atomic<int> passkey_{-1};
    std::atomic<bool> ended_{false}, subscribed_{false};
    bool initialized_ = false, host_ = false, mouse_ = false;
};

} // namespace wolfy
