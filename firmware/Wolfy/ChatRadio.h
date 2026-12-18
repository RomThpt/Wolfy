#pragma once

#include "Chat.h"
#include "PacketRadio.h"

namespace wolfy {

template<size_t PacketSize = sizeof(ChatPacket::bytes)>
class ChatRadio {
public:
    bool start() {
        const auto settings = radioSettings.state();
        if (!settings.available || !settings.config.france || !settings.antenna || !link_.prepare()) return false;
        ConfigLoRa_t config;
        config.frequency = RadioConfig::frequency;
        config.bandwidth = 125;
        config.spreadingFactor = settings.config.spreadingFactor;
        config.codingRate = 5;
        config.syncWord = 0x12;
        config.preambleLength = 8;
        config.power = RadioConfig::power;
        listening_ = link_.radio.begin(config) == RADIOLIB_ERR_NONE && link_.ready() &&
                     link_.radio.startReceive() == RADIOLIB_ERR_NONE;
        return listening_;
    }

    ChatRead read(uint8_t (&bytes)[PacketSize]) {
        if (!listening_) return ChatRead::Error;
        if (!digitalRead(LORA_IRQ)) return ChatRead::Idle;
        auto& radio = link_.radio;
        if (radio.standby() != RADIOLIB_ERR_NONE) return ChatRead::Error;
        const auto flags = radio.getIrqFlags();
        const auto length = radio.getPacketLength();
        const auto result = radio.readData(bytes, PacketSize);
        if (result != RADIOLIB_ERR_NONE && result != RADIOLIB_ERR_CRC_MISMATCH)
            return ChatRead::Error;
        if (radio.startReceive() != RADIOLIB_ERR_NONE) return ChatRead::Error;
        return (flags & RADIOLIB_SX126X_IRQ_RX_DONE) && result == RADIOLIB_ERR_NONE && PacketSize == length
                   ? ChatRead::Received : ChatRead::Idle;
    }

    bool send(const uint8_t (&bytes)[PacketSize], bool antenna) {
        if (!listening_ || !antenna || !radioSettings.permits()) return false;
        return link_.radio.transmit(bytes, PacketSize) == RADIOLIB_ERR_NONE &&
               link_.radio.startReceive() == RADIOLIB_ERR_NONE;
    }

    bool stop() {
        listening_ = false;
        return link_.stop();
    }

private:
    PacketRadio link_;
    bool listening_ = false;
};

} // namespace wolfy
