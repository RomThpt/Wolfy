#pragma once

#include "Fsk.h"
#include "PacketRadio.h"

namespace wolfy {

class FskDevice {
public:
    bool transmitEnabled() const { return radioSettings.permits(); }

    bool start() {
        const auto settings = radioSettings.state();
        if (!settings.available || !settings.config.france || !settings.antenna || !link_.prepare()) return false;
        auto& radio = link_.radio;
        ConfigFSK_t config;
        config.frequency = RadioConfig::frequency;
        config.bitRate = settings.config.bitRate();
        config.frequencyDeviation = settings.config.deviation();
        config.receiverBandwidth = 156.2f;
        config.preambleLength = 32;
        config.power = RadioConfig::power;
        uint8_t sync[]{0x57, 0x46, 0x53, 0x4b};
        listening_ = radio.beginFSK(config) == RADIOLIB_ERR_NONE && link_.ready() &&
                     radio.setDataShaping(RADIOLIB_SHAPING_0_5) == RADIOLIB_ERR_NONE &&
                     radio.setSyncWord(sync, sizeof sync) == RADIOLIB_ERR_NONE &&
                     radio.fixedPacketLengthMode(sizeof(FskPacket::bytes)) == RADIOLIB_ERR_NONE &&
                     radio.startReceive() == RADIOLIB_ERR_NONE;
        return listening_;
    }

    FskRead read(FskPacket& packet) {
        if (!listening_) return FskRead::Error;
        if (!digitalRead(LORA_IRQ)) return FskRead::Idle;
        auto& radio = link_.radio;
        if (radio.standby() != RADIOLIB_ERR_NONE) return FskRead::Error;
        const auto flags = radio.getIrqFlags();
        if (!(flags & RADIOLIB_SX126X_IRQ_RX_DONE)) return FskRead::Error;
        const auto size = radio.getPacketLength();
        const auto result = radio.readData(packet.bytes, sizeof packet.bytes);
        if (result != RADIOLIB_ERR_NONE && result != RADIOLIB_ERR_CRC_MISMATCH)
            return FskRead::Error;
        if (radio.startReceive() != RADIOLIB_ERR_NONE) return FskRead::Error;
        return result == RADIOLIB_ERR_NONE && size == sizeof packet.bytes
                   ? FskRead::Received : FskRead::Idle;
    }

    bool send(const FskPacket& packet, bool antenna) {
        if (!listening_ || !antenna || !radioSettings.permits()) return false;
        return link_.radio.transmit(packet.bytes, sizeof packet.bytes) == RADIOLIB_ERR_NONE &&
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
