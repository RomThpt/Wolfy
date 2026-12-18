#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace wolfy {

struct MeshtasticText {
    static constexpr size_t limit = 233;
    char text[limit + 1]{};
    uint32_t sender = 0;
    uint32_t id = 0;
};

// Meshtastic radio header and the LongFast public-channel Data subset.
struct MeshtasticFrame {
    static constexpr size_t header = 16, capacity = 255, draftLimit = 32;
    static constexpr uint32_t broadcast = 0xffffffff;
    static constexpr uint8_t channel = 8, textPort = 1;
    static constexpr uint8_t publicKey[]{
        0xd4, 0xf1, 0xbb, 0x3a, 0x20, 0x29, 0x07, 0x59,
        0xf0, 0xbc, 0xff, 0xab, 0xcf, 0x4e, 0x69, 0x01
    };

    uint8_t bytes[capacity]{};
    size_t size = 0;

    template<class Cipher>
    bool encode(const char* text, uint32_t sender, uint32_t id, Cipher& cipher) {
        size = 0;
        size_t length = 0;
        while (length <= draftLimit && text[length] >= ' ' && text[length] <= '~') ++length;
        if (!length || length > draftLimit || text[length] || !validSender(sender) || !id ||
            !text[std::strspn(text, " ")]) return false;

        put32(bytes, broadcast);
        put32(bytes + 4, sender);
        put32(bytes + 8, id);
        bytes[12] = 0; // Zero hops, no acknowledgment, no gateway origin.
        bytes[13] = channel;
        bytes[14] = 0; // No next-hop preference.
        const uint8_t senderByte = uint8_t(sender);
        bytes[15] = senderByte ? senderByte : 0xff; // Upstream relay sender convention.
        auto* body = bytes + header;
        body[0] = 0x08; // Data.portnum
        body[1] = textPort;
        body[2] = 0x12; // Data.payload
        body[3] = uint8_t(length);
        std::memcpy(body + 4, text, length);
        body[4 + length] = 0x48; // Data.bitfield: no MQTT permission.
        body[5 + length] = 0;
        if (!crypt(cipher, sender, id, body, length + 6)) return false;
        size = header + length + 6;
        return true;
    }

    template<class Cipher>
    bool decode(MeshtasticText& message, Cipher& cipher) {
        if (size <= header || size > capacity || get32(bytes) != broadcast || bytes[13] != channel)
            return false;
        const uint32_t sender = get32(bytes + 4), id = get32(bytes + 8);
        auto* body = bytes + header;
        if (!validSender(sender) || !id || !crypt(cipher, sender, id, body, size - header)) return false;
        return parse(body, bytes + size, message, sender, id);
    }

    static bool validSender(uint32_t node) { return node >= 10 && node != broadcast; }

private:
    static void put32(uint8_t* bytes, uint32_t value) {
        for (int i = 0; i < 4; ++i) bytes[i] = uint8_t(value >> (i * 8));
    }

    static uint32_t get32(const uint8_t* bytes) {
        uint32_t value = 0;
        for (int i = 0; i < 4; ++i) value |= uint32_t(bytes[i]) << (i * 8);
        return value;
    }

    template<class Cipher>
    static bool crypt(Cipher& cipher, uint32_t sender, uint32_t id, uint8_t* body, size_t count) {
        uint8_t counter[16]{};
        put32(counter, id);
        put32(counter + 8, sender);
        return cipher(publicKey, counter, body, count);
    }

    static bool varint(const uint8_t*& pos, const uint8_t* end, uint64_t& value) {
        value = 0;
        for (unsigned shift = 0; pos != end && shift < 64; shift += 7) {
            const uint8_t byte = *pos++;
            if (shift == 63 && byte > 1) return false;
            value |= uint64_t(byte & 0x7f) << shift;
            if (!(byte & 0x80)) return true;
        }
        return false;
    }

    static bool parse(const uint8_t* pos, const uint8_t* end, MeshtasticText& message,
                      uint32_t sender, uint32_t id) {
        const uint8_t* text = nullptr;
        size_t length = 0;
        uint64_t port = 0;
        while (pos != end) {
            uint64_t tag = 0, value = 0;
            if (!varint(pos, end, tag) || tag < 8 || tag > UINT32_MAX) return false;
            switch (tag & 7) {
            case 0:
                if (!varint(pos, end, value)) return false;
                if (tag == 0x08) port = value;
                continue;
            case 1: value = 8; break;
            case 2: if (!varint(pos, end, value)) return false; break;
            case 5: value = 4; break;
            default: return false;
            }
            if (value > uint64_t(end - pos)) return false;
            if (tag == 0x12) { text = pos; length = size_t(value); }
            pos += size_t(value);
        }
        if (port != textPort || !length || length > MeshtasticText::limit) return false;
        MeshtasticText decoded{};
        if (!displayText(text, text + length, decoded.text)) return false;
        decoded.sender = sender;
        decoded.id = id;
        message = decoded;
        return true;
    }

    // The device font supports the printable ASCII used by the composer.
    // Replace each other UTF-8 code point once and map line breaks to spaces.
    static bool displayText(const uint8_t* pos, const uint8_t* end, char* out) {
        while (pos != end) {
            const uint8_t lead = *pos++;
            if (lead < 0x80) {
                if (!lead || lead == 0x7f) return false;
                *out++ = lead < 0x20 ? ' ' : char(lead);
                continue;
            }
            if (lead < 0xc2 || lead > 0xf4) return false;
            const int count = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
            if (end - pos < count) return false;
            if ((lead == 0xe0 && *pos < 0xa0) || (lead == 0xed && *pos >= 0xa0) ||
                (lead == 0xf0 && *pos < 0x90) || (lead == 0xf4 && *pos >= 0x90)) return false;
            for (int i = 0; i < count; ++i) if ((*pos++ & 0xc0) != 0x80) return false;
            *out++ = '?';
        }
        *out = 0;
        return true;
    }
};

enum class MeshtasticEvent { Idle, Received, Sent, Error };
enum class MeshtasticSend { Started, Locked, Airtime, Error };

} // namespace wolfy
