#pragma once

#include <esp_random.h>
#include <mbedtls/aes.h>
#include "Meshtastic.h"
#include "PacketRadio.h"
#include "RadioSettings.h"

namespace wolfy {

class MeshtasticDevice {
public:
    bool canListen() const {
        const auto state = radioSettings.state();
        return state.available && state.config.france && state.antenna;
    }

    bool canSend() const { return radioSettings.permits(); }

    bool start() {
        if (!canListen() || !link_.prepare()) return false;
        ConfigLoRa_t modem;
        modem.frequency = 869.525f;
        modem.bandwidth = 250;
        modem.spreadingFactor = 11;
        modem.codingRate = 5;
        modem.syncWord = 0x2b;
        modem.preambleLength = 16;
        modem.power = RadioConfig::power;
        auto& radio = link_.radio;
        if (radio.begin(modem) != RADIOLIB_ERR_NONE || !link_.ready() ||
            radio.setCRC(RADIOLIB_SX126X_LORA_CRC_ON) != RADIOLIB_ERR_NONE ||
            radio.startReceive() != RADIOLIB_ERR_NONE) return false;
        // Channel text needs a wire sender ID, with no persistent profile.
        node_ = esp_random();
        if (!MeshtasticFrame::validSender(node_)) node_ ^= 0x80000000;
        nextId_ = esp_random();
        return true;
    }

    MeshtasticSend send(const char* text) {
        if (!node_ || sending_) return MeshtasticSend::Error;
        if (!canSend()) return MeshtasticSend::Locked;
        MeshtasticFrame frame;
        if (++nextId_ == 0) ++nextId_;
        if (!frame.encode(text, node_, nextId_, cipher_)) return MeshtasticSend::Error;
        auto& radio = link_.radio;
        if (radio.standby() != RADIOLIB_ERR_NONE) return MeshtasticSend::Error;
        const auto result = radio.startTransmit(frame.bytes, frame.size);
        if (result == RADIOLIB_ERR_UPLINK_UNAVAILABLE) {
            if (radio.startReceive() != RADIOLIB_ERR_NONE) return MeshtasticSend::Error;
            return canSend() ? MeshtasticSend::Airtime : MeshtasticSend::Locked;
        }
        if (result != RADIOLIB_ERR_NONE) return MeshtasticSend::Error;
        txSince_ = millis();
        sending_ = true;
        return MeshtasticSend::Started;
    }

    MeshtasticEvent poll(MeshtasticText& message) {
        if (!node_) return MeshtasticEvent::Error;
        const bool interrupt = digitalRead(LORA_IRQ);
        if (sending_) return pollSend(interrupt);
        if (!interrupt) return MeshtasticEvent::Idle;

        MeshtasticFrame frame;
        auto& radio = link_.radio;
        if (radio.standby() != RADIOLIB_ERR_NONE) return MeshtasticEvent::Error;
        if (!(radio.getIrqFlags() & RADIOLIB_SX126X_IRQ_RX_DONE)) return MeshtasticEvent::Error;
        frame.size = radio.getPacketLength();
        const auto result = radio.readData(frame.bytes, sizeof frame.bytes);
        if (result != RADIOLIB_ERR_NONE && result != RADIOLIB_ERR_CRC_MISMATCH)
            return MeshtasticEvent::Error;
        if (radio.startReceive() != RADIOLIB_ERR_NONE) return MeshtasticEvent::Error;
        MeshtasticText decoded;
        if (result != RADIOLIB_ERR_NONE || !frame.decode(decoded, cipher_) || decoded.sender == node_)
            return MeshtasticEvent::Idle;
        for (const auto& seen : recent_) {
            if (seen.sender == decoded.sender && seen.id == decoded.id) return MeshtasticEvent::Idle;
        }
        recent_[recentNext_] = {decoded.sender, decoded.id};
        recentNext_ = (recentNext_ + 1) % (sizeof recent_ / sizeof *recent_);
        message = decoded;
        return MeshtasticEvent::Received;
    }

    bool stop() {
        node_ = nextId_ = 0;
        sending_ = false;
        recentNext_ = 0;
        for (auto& seen : recent_) seen = {};
        return link_.stop();
    }

private:
    static bool cipher_(const uint8_t* key, uint8_t* counter, uint8_t* data, size_t size) {
        mbedtls_aes_context ctx;
        mbedtls_aes_init(&ctx);
        uint8_t stream[16]{};
        size_t offset = 0;
        const bool ok = mbedtls_aes_setkey_enc(&ctx, key, 128) == 0 &&
                        mbedtls_aes_crypt_ctr(&ctx, size, &offset, counter, stream, data, data) == 0;
        mbedtls_aes_free(&ctx);
        return ok;
    }

    MeshtasticEvent pollSend(bool interrupt) {
        if (!interrupt) return millis() - txSince_ < 1000
            ? MeshtasticEvent::Idle : MeshtasticEvent::Error;
        auto& radio = link_.radio;
        if (!(radio.getIrqFlags() & RADIOLIB_SX126X_IRQ_TX_DONE) ||
            radio.finishTransmit() != RADIOLIB_ERR_NONE ||
            radio.startReceive() != RADIOLIB_ERR_NONE) return MeshtasticEvent::Error;
        sending_ = false;
        return MeshtasticEvent::Sent;
    }

    PacketRadio link_;
    struct Seen { uint32_t sender, id; } recent_[8]{};
    size_t recentNext_ = 0;
    uint32_t node_ = 0, nextId_ = 0, txSince_ = 0;
    bool sending_ = false;
};

} // namespace wolfy
