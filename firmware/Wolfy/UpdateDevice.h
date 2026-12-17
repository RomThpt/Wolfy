#pragma once

#include <Arduino.h>
#include <esp_ota_ops.h>
#include <mbedtls/ecdsa.h>
#include <mbedtls/sha256.h>
#include "Firmware.h"

namespace wolfy {

class UpdateFlash {
public:
    bool authenticate(const firmware::Header& header) const {
        // Uncompressed P-256 point from tools/update/firmware.pub.pem.
        static constexpr uint8_t key[]{
            0x04, 0x18, 0xa2, 0xda, 0xe9, 0xf5, 0xb9, 0xbc, 0xb9, 0x7c, 0x58, 0x96, 0x5a,
            0xd1, 0xe4, 0xc3, 0x5f, 0xe4, 0xac, 0x9b, 0xfa, 0x8a, 0xb9, 0x5c, 0xa5, 0x87,
            0x9e, 0xdf, 0xad, 0x69, 0x47, 0x41, 0x7c, 0x0f, 0xff, 0x77, 0xc6, 0x16, 0x98,
            0x52, 0xb7, 0x79, 0x26, 0x90, 0x06, 0x2c, 0x52, 0xda, 0x0a, 0x1e, 0xed, 0x6a,
            0xa9, 0xe6, 0xa4, 0x00, 0x70, 0xd6, 0xfc, 0xab, 0xad, 0x80, 0x9b, 0xed, 0xa9
        };
        mbedtls_ecp_group group;
        mbedtls_ecp_point point;
        mbedtls_mpi r, s;
        mbedtls_ecp_group_init(&group);
        mbedtls_ecp_point_init(&point);
        mbedtls_mpi_init(&r);
        mbedtls_mpi_init(&s);
        uint8_t hash[32];
        const bool ok =
            !mbedtls_sha256(header.bytes, 64, hash, 0) &&
            !mbedtls_ecp_group_load(&group, MBEDTLS_ECP_DP_SECP256R1) &&
            !mbedtls_ecp_point_read_binary(&group, &point, key, sizeof key) &&
            !mbedtls_mpi_read_binary(&r, header.bytes + 64, 32) &&
            !mbedtls_mpi_read_binary(&s, header.bytes + 96, 32) &&
            !mbedtls_ecdsa_verify(&group, hash, sizeof hash, &point, &r, &s);
        mbedtls_mpi_free(&s);
        mbedtls_mpi_free(&r);
        mbedtls_ecp_point_free(&point);
        mbedtls_ecp_group_free(&group);
        return ok;
    }

    bool begin() {
        const auto* running = esp_ota_get_running_partition();
        const auto* boot = esp_ota_get_boot_partition();
        target_ = esp_ota_get_next_update_partition(nullptr);
        // Refuse unknown layouts and pending boots. Only erase as blocks arrive.
        if (!known(running) || !known(target_) || !boot || running->address != boot->address ||
            target_->address == running->address) return false;
        writing_ = esp_ota_begin(target_, OTA_WITH_SEQUENTIAL_WRITES, &handle_) == ESP_OK;
        return writing_;
    }

    bool append(const uint8_t* data, size_t count) {
        return writing_ && esp_ota_write(handle_, data, count) == ESP_OK;
    }

    bool verify(const firmware::Header& header) {
        if (!writing_) return false;
        writing_ = false; // esp_ota_end consumes the handle even on validation failure.
        if (esp_ota_end(handle_) != ESP_OK) return false;
        const void* mapped;
        esp_partition_mmap_handle_t mapping;
        if (esp_partition_mmap(target_, 0, header.length(), ESP_PARTITION_MMAP_DATA,
                               &mapped, &mapping) != ESP_OK) return false;
        const auto* data = static_cast<const uint8_t*>(mapped);
        uint8_t hash[32];
        checked_ = header.matchesBuild(data) && !mbedtls_sha256(data, header.length(), hash, 0) &&
                   !std::memcmp(hash, header.digest(), sizeof hash);
        esp_partition_munmap(mapping);
        return checked_;
    }

    bool select() { return checked_ && esp_ota_set_boot_partition(target_) == ESP_OK; }

    void abort() {
        if (writing_) esp_ota_abort(handle_);
        writing_ = checked_ = false;
        target_ = nullptr;
    }

private:
    static bool known(const esp_partition_t* p) {
        return p && p->type == ESP_PARTITION_TYPE_APP && p->size == firmware::slotSize &&
               ((p->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_0 && p->address == 0x10000) ||
                (p->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_1 && p->address == 0x310000));
    }

    const esp_partition_t* target_ = nullptr;
    esp_ota_handle_t handle_{};
    bool writing_ = false, checked_ = false;
};

class UpdateDevice {
public:
    bool start() {
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE && defined(ARDUINO_ARDUINO_NESSO_N1)
        Serial.begin(115200);
        Serial.setTxTimeoutMs(0);
        for (int n = Serial.available(); n > 0; --n) Serial.read();
        receiver_.start();
        return true;
#else
        return false;
#endif
    }

    firmware::State poll(uint32_t now) { return receiver_.poll(now, Serial, flash_); }
    int percent() const { return receiver_.percent(); }
    uint32_t release() const { return receiver_.release(); }
    firmware::State install() { return receiver_.install(flash_); }
    void cancel() { receiver_.stop(flash_, firmware::State::Cancelled); }

private:
    firmware::Receiver receiver_;
    UpdateFlash flash_;
};

} // namespace wolfy
