#pragma once

#include <atomic>
#include <esp_http_server.h>
#include <esp32-hal-alloc-ble-mem.h> // Keep BLE memory available without starting the radio.
#include <nimble/nimble_port.h>
#include <host/ble_hs.h>
#include <host/util/util.h>
#include <services/bas/ble_svc_bas.h>
#include <services/gap/ble_svc_gap.h>
#include <services/gatt/ble_svc_gatt.h>
#include "LocalAP.h"
#include "Nearby.h"
#include "NearbyBeacon.h"
#include "Theme.h"

namespace wolfy {

class NearbyDevice {
public:
    bool start(NearbyMode mode, uint8_t level, Nearby::Password& password) {
        level_ = level;
        if (mode == NearbyMode::Ble) return startBle(level);
        if (!ap_.start("Wolfy")) return false;
        std::memcpy(password, ap_.password(), sizeof(password));
        // Snapshot on the UI task before starting the HTTP server.
        background_ = rgb24(theme::color(1));
        accent_ = rgb24(theme::color(4));
        text_ = rgb24(theme::color(5));
        httpd_config_t config = HTTPD_DEFAULT_CONFIG();
        config.max_open_sockets = 2;
        config.lru_purge_enable = true;
        config.recv_wait_timeout = config.send_wait_timeout = 1;
        if (httpd_start(&server_, &config) != ESP_OK) return false;
        httpd_uri_t root{};
        root.uri = "/";
        root.method = HTTP_GET;
        root.handler = page;
        root.user_ctx = this;
        return httpd_register_uri_handler(server_, &root) == ESP_OK;
    }

    bool startBeacon(Nearby::BeaconName& name) {
        if (!startHost(false, 0)) return false;
        beacon_ = advertiseBeacon(name, gap, this);
        return beacon_;
    }

    bool advertising() const {
        return beacon_ && !ended_ && ble_hs_synced() && ble_gap_adv_active();
    }

    bool publish(uint8_t level) {
        if (level != level_) {
            if (ble_ && ble_svc_bas_battery_level_set(level) != 0) return false;
            level_ = level;
        }
        return ble_ ? !ended_ && ble_hs_synced() : server_ && ap_.active();
    }

    bool stop() {
        if (host_) {
            // Try immediate cancellation, then shut down the host even if
            // the controller has already ended the advertisement.
            if (beacon_) ble_gap_adv_stop();
            if (nimble_port_stop() != 0) return false;
            host_ = beacon_ = false;
        }
        if (ble_ && nimble_port_deinit() != ESP_OK) return false;
        ble_ = false;
        if (server_ && httpd_stop(server_) == ESP_OK) server_ = nullptr;
        return ap_.stop() && !server_;
    }

private:
    static unsigned rgb24(uint16_t c) {
        return ((c & 0xf800u) << 8) | ((c & 0x07e0u) << 5) | ((c & 0x001fu) << 3);
    }

    static esp_err_t page(httpd_req_t* request) {
        const auto& device = *static_cast<NearbyDevice*>(request->user_ctx);
        char body[512];
        snprintf(body, sizeof(body),
                 "<!doctype html><meta name=viewport content='width=device-width'>"
                 "<meta http-equiv=refresh content=5><title>Wolfy battery</title>"
                 "<style>body{background:#%06x;color:#%06x;text-align:center;"
                 "font:1rem system-ui;padding-top:18vh}strong{display:block;color:#%06x;"
                 "font-size:5rem}</style><h1>Wolfy battery</h1><strong>%u%%</strong>"
                 "<p>Refreshes every 5 seconds</p>", device.background_, device.text_,
                 device.accent_, unsigned(device.level_.load()));
        httpd_resp_set_hdr(request, "Cache-Control", "no-store");
        return httpd_resp_sendstr(request, body);
    }

    // One peripheral session per action. Disconnect ends the session.
    static int gap(ble_gap_event* event, void* context) {
        if (event->type == BLE_GAP_EVENT_DISCONNECT ||
            event->type == BLE_GAP_EVENT_ADV_COMPLETE ||
            (event->type == BLE_GAP_EVENT_CONNECT && event->connect.status != 0)) {
            static_cast<NearbyDevice*>(context)->ended_ = true;
        }
        return 0;
    }

    bool startHost(bool battery, uint8_t level) {
        if (nimble_port_init() != ESP_OK) return false;
        ble_ = true;
        ended_ = false;
        if (battery) {
            ble_svc_gap_init();
            ble_svc_gatt_init();
            ble_svc_bas_init();
            if (ble_svc_gap_device_name_set("Wolfy") || ble_svc_bas_battery_level_set(level)) return false;
        }

        // Check task allocation and bound the wait for controller sync.
        auto run = [](void*) {
            nimble_port_run();
            vTaskDelete(nullptr);
        };
        host_ = xTaskCreate(run, "nearby", NIMBLE_HS_STACK_SIZE, nullptr,
                            configMAX_PRIORITIES - 4, nullptr) == pdPASS;
        if (!host_) return false;
        const uint32_t since = millis();
        while (!ble_hs_synced() && millis() - since < 2000) delay(5);
        return ble_hs_synced();
    }

    bool startBle(uint8_t level) {
        uint8_t addressType;
        if (!startHost(true, level) || ble_hs_util_ensure_addr(0) ||
            ble_hs_id_infer_auto(0, &addressType)) return false;

        ble_uuid16_t uuid = BLE_UUID16_INIT(BLE_SVC_BAS_UUID16);
        ble_hs_adv_fields fields{};
        fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
        fields.uuids16 = &uuid;
        fields.num_uuids16 = fields.uuids16_is_complete = 1;
        fields.name = reinterpret_cast<const uint8_t*>("Wolfy");
        fields.name_len = 5;
        fields.name_is_complete = 1;
        ble_gap_adv_params params{};
        params.conn_mode = BLE_GAP_CONN_MODE_UND;
        params.disc_mode = BLE_GAP_DISC_MODE_GEN;
        return ble_gap_adv_set_fields(&fields) == 0 &&
               ble_gap_adv_start(addressType, nullptr, Nearby::limitMs, &params, gap, this) == 0;
    }

    unsigned background_ = 0, text_ = 0, accent_ = 0;
    LocalAP ap_;
    httpd_handle_t server_ = nullptr;
    std::atomic<uint8_t> level_{0};
    std::atomic<bool> ended_{false};
    bool ble_ = false;
    bool host_ = false;
    bool beacon_ = false;
};

} // namespace wolfy
