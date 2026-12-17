#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#if defined(WOLFY_WALKIE_TX) && WOLFY_WALKIE_TX
#error "Walkie TX locked pending regional, antenna and board validation"
#endif

namespace wolfy {

// One session between two explicitly addressed peers. Sequence numbers
// never wrap in a session. Only the newest accepted text stays in memory.
class WalkiePeer {
public:
    static constexpr size_t limit = 20;
    static constexpr size_t header = 10;
    struct Packet {
        uint8_t bytes[header + limit + 1]{};
        size_t length = 0;
    };

    bool start(uint16_t local, uint16_t remote) {
        *this = {};
        if (!local || !remote || local == remote) return false;
        local_ = local;
        remote_ = remote;
        return true;
    }

    bool compose(const char* text, size_t count, Packet& out) {
        out = {};
        if (!local_ || sent_ == UINT16_MAX || !text ||
            !validText(reinterpret_cast<const uint8_t*>(text), count)) return false;
        auto* p = out.bytes;
        std::memcpy(p, "WK1", 3);
        put(p + 3, local_);
        put(p + 5, remote_);
        put(p + 7, ++sent_);
        p[9] = count;
        std::memcpy(p + header, text, count);
        p[header + count] = checksum(p, header + count);
        out.length = header + count + 1;
        return true;
    }

    bool receive(const uint8_t* p, size_t length) {
        if (!local_ || !p || length < header + 2 || length > sizeof(Packet::bytes) ||
            std::memcmp(p, "WK1", 3) || get(p + 3) != remote_ || get(p + 5) != local_ ||
            get(p + 7) <= received_ || length != header + p[9] + 1 ||
            checksum(p, length - 1) != p[length - 1] || !validText(p + header, p[9]))
            return false;
        received_ = get(p + 7);
        std::memcpy(inbox_, p + header, p[9]);
        inbox_[p[9]] = '\0';
        return true;
    }

    const char* inbox() const { return inbox_; }

private:
    static bool validText(const uint8_t* bytes, size_t count) {
        if (!count || count > limit) return false;
        bool ink = false;
        for (size_t i = 0; i < count; ++i) {
            if (bytes[i] < 32 || bytes[i] > 126) return false;
            if (bytes[i] != ' ') ink = true;
        }
        return ink;
    }

    static uint16_t get(const uint8_t* p) { return p[0] | p[1] << 8; }
    static void put(uint8_t* p, uint16_t value) { p[0] = value; p[1] = value >> 8; }

    // CRC-8/SMBUS detects accidental damage. There is no authentication.
    static uint8_t checksum(const uint8_t* bytes, size_t count) {
        uint8_t crc = 0;
        for (size_t i = 0; i < count; ++i) {
            crc ^= bytes[i];
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc << 1) ^ ((crc & 0x80) ? 7 : 0);
        }
        return crc;
    }

    uint16_t local_ = 0, remote_ = 0, sent_ = 0, received_ = 0;
    char inbox_[limit + 1]{};
};

// The only transport in this build passes a packet directly to a second
// local endpoint. No SPI, listening, automatic replies or retries.
class WalkieDevice {
public:
    bool start() { return peers_[0].start(1, 2) && peers_[1].start(2, 1); }
    void stop() { *this = {}; }

    bool send(bool side, const char* text, size_t length) {
        WalkiePeer::Packet packet;
        return peers_[side].compose(text, length, packet) &&
               peers_[!side].receive(packet.bytes, packet.length);
    }

    const char* inbox(bool side) const { return peers_[side].inbox(); }

private:
    WalkiePeer peers_[2];
};

} // namespace wolfy
