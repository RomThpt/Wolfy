#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace wolfy {

enum class ChatRegion { None, EU868 };
struct ChatPolicy {
    ChatRegion region = ChatRegion::None;
    bool boardVerified = false;
    bool allowTransmit = false;
    constexpr bool permits(bool antenna) const {
        return region == ChatRegion::EU868 && boardVerified && allowTransmit && antenna;
    }
};
#if defined(WOLFY_CHAT_EU868_VERIFIED) && WOLFY_CHAT_EU868_VERIFIED == 1
inline constexpr ChatPolicy chatPolicy{ChatRegion::EU868, true, true};
#else
inline constexpr ChatPolicy chatPolicy{};
#endif
enum class ChatRead { Idle, Received, Error };

struct ChatPeer {
    uint32_t local = 0, remote = 0;
    uint8_t key[32]{};

    void clearKey() {
        for (volatile uint8_t& byte : key) byte = 0;
    }

    bool valid() const {
        uint8_t any = 0, all = 0xff;
        for (auto byte : key) {
            any |= byte;
            all &= byte;
        }
        return local && remote && local != remote && any && all != 0xff;
    }
};

struct ChatPacket {
    static constexpr int header = 19, body = 29, tag = 16;
    uint8_t bytes[header + body + tag]{};

    uint32_t source() const { return get(bytes + 3, 4); }
    uint32_t destination() const { return get(bytes + 7, 4); }
    uint64_t counter() const { return get(bytes + 11, 8); }
    bool validHeader() const {
        return bytes[0] == 'W' && bytes[1] == 'C' && bytes[2] == 1 &&
               source() && destination() && source() != destination() && counter();
    }
    void address(const ChatPeer& peer, uint64_t sequence) {
        bytes[0] = 'W';
        bytes[1] = 'C';
        bytes[2] = 1;
        put(bytes + 3, peer.local, 4);
        put(bytes + 7, peer.remote, 4);
        put(bytes + 11, sequence, 8);
    }

private:
    static uint64_t get(const uint8_t* src, int size) {
        uint64_t value = 0;
        while (size) value = (value << 8) | src[--size];
        return value;
    }
    static void put(uint8_t* dst, uint64_t value, int size) {
        while (size--) {
            *dst++ = uint8_t(value);
            value >>= 8;
        }
    }
};

using ChatText = char[ChatPacket::body];

template<class Cipher, class Store>
class ChatCodec {
public:
    ChatCodec(const ChatPeer& peer, Cipher& cipher, Store& store)
        : peer_(peer), cipher_(cipher), store_(store) {}

    bool seal(ChatPacket& packet, const char* text) {
        packet = {};
        if (!peer_.valid() || !text) return false;
        size_t length = 0;
        while (length < sizeof(ChatText) && text[length]) ++length;
        if (!printable(reinterpret_cast<const uint8_t*>(text), length)) return false;
        uint64_t counter;
        // Reserve before encryption, including on failure. Never retry a nonce.
        if (!store_.next(counter) || !counter) return false;
        uint8_t plain[ChatPacket::body]{uint8_t(length)};
        std::memcpy(plain + 1, text, length);
        packet.address(peer_, counter);
        if (cipher_.encrypt(peer_.key, packet, plain)) return true;
        packet = {};
        return false;
    }

    bool open(const ChatPacket& packet, ChatText& text) {
        if (!peer_.valid() || !packet.validHeader() || packet.destination() != peer_.local ||
            packet.source() != peer_.remote) return false;
        uint8_t plain[ChatPacket::body]{};
        if (!cipher_.decrypt(peer_.key, packet, plain) || !printable(plain + 1, plain[0]))
            return false;
        for (size_t i = 1 + plain[0]; i < sizeof plain; ++i) if (plain[i]) return false;
        // Persist the replay watermark before making the plaintext visible.
        if (!store_.accept(packet.counter())) return false;
        std::memcpy(text, plain + 1, plain[0]);
        text[plain[0]] = 0;
        return true;
    }

private:
    static bool printable(const uint8_t* bytes, size_t count) {
        if (!count || count >= sizeof(ChatText)) return false;
        bool ink = false;
        for (size_t i = 0; i < count; ++i) {
            if (bytes[i] < 32 || bytes[i] > 126) return false;
            if (bytes[i] != ' ') ink = true;
        }
        return ink;
    }

    const ChatPeer& peer_;
    Cipher& cipher_;
    Store& store_;
};

} // namespace wolfy
