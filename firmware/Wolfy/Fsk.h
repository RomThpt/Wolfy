#pragma once

#include <stddef.h>
#include <stdint.h>

namespace wolfy {

// No enabled shipping profile. A reviewed build may approve this single
// channel and board combination. The antenna still needs session confirmation.
enum class FskRegion { None, EU868 };
struct FskPolicy {
    FskRegion region = FskRegion::None;
    bool boardVerified = false;
    bool allowTransmit = false;

    constexpr bool permits(bool antenna) const {
        return allowTransmit && boardVerified && region == FskRegion::EU868 && antenna;
    }
};
inline constexpr FskPolicy fskPolicy{};

enum class FskRead { Idle, Received, Error };

// Fixed-length addressed datagram. The modem also checks a two-byte CRC.
struct FskPacket {
    uint8_t bytes[10]{};

    static FskPacket make(uint8_t pair, bool sideB, uint16_t sequence, uint8_t value) {
        FskPacket p{{'W', 'F', 1, pair, uint8_t(sideB ? 2 : 1), uint8_t(sideB ? 1 : 2),
                     uint8_t(sequence), uint8_t(sequence >> 8), value}};
        p.bytes[9] = p.checksum();
        return p;
    }

    uint16_t sequence() const { return bytes[6] | uint16_t(bytes[7]) << 8; }
    uint8_t value() const { return bytes[8]; }

    bool accepts(uint8_t pair, bool sideB, uint16_t last) const {
        return pair >= 1 && pair <= 16 && bytes[0] == 'W' && bytes[1] == 'F' && bytes[2] == 1 &&
               bytes[3] == pair && bytes[4] == (sideB ? 1 : 2) && bytes[5] == (sideB ? 2 : 1) &&
               sequence() > last && checksum() == bytes[9];
    }

private:
    uint8_t checksum() const {
        uint8_t crc = 0;
        for (size_t i = 0; i < sizeof bytes - 1; ++i) {
            crc ^= bytes[i];
            for (int bit = 0; bit < 8; ++bit) crc = (crc << 1) ^ ((crc & 0x80) ? 7 : 0);
        }
        return crc;
    }
};

} // namespace wolfy
