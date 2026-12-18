#include <cassert>
#include <cstring>
#include <utility>
#include "ChatApp.h"
#include "ChatStore.h"

using namespace wolfy;

#ifdef WOLFY_CHAT_MBEDTLS
#include "ChatCrypto.h"
using Cipher = ChatAes;
#else
// Portable test double. Remember a single call to verify binding of the
// complete packet and pair key. Run the same suite against ChatAes separately.
struct Cipher {
    ChatPacket expected;
    uint8_t expectedKey[32]{}, original[ChatPacket::body]{};
    bool encrypt(const uint8_t* key, ChatPacket& packet, const uint8_t* plain) {
        expected = packet;
        std::memcpy(expectedKey, key, sizeof expectedKey);
        std::memcpy(original, plain, sizeof original);
        return true;
    }
    bool decrypt(const uint8_t* key, const ChatPacket& packet, uint8_t* plain) {
        if (std::memcmp(expectedKey, key, sizeof expectedKey) ||
            std::memcmp(&packet, &expected, sizeof packet)) return false;
        std::memcpy(plain, original, sizeof original);
        return true;
    }
};
#endif

template<int Slot>
struct Memory {
    inline static ChatRecord record{};
    inline static bool missing = false, writeError = false, readbackError = false;
    bool wrote = false;
    bool begin(const char* name, bool) { return !std::strcmp(name, "wolfy-chat"); }
    void end() {}
    size_t getBytes(const char* key, void* dst, size_t size) {
        assert(!std::strcmp(key, "pair1") && size == sizeof record);
        if (missing || (readbackError && wrote)) return 0;
        std::memcpy(dst, &record, size);
        return size;
    }
    size_t putBytes(const char* key, const void* src, size_t size) {
        assert(!std::strcmp(key, "pair1") && size == sizeof record);
        if (writeError) return 0;
        std::memcpy(&record, src, size);
        wrote = true;
        return size;
    }
};

static void packets() {
    using A = Memory<0>;
    using B = Memory<1>;
    ChatStore<A> a, stale;
    ChatStore<B> b;
    A::missing = true;
    assert(!a.load());
    A::missing = false;
    A::record.peer = {0x12345678, 0x87654321};
    assert(!a.load());
    std::memset(A::record.peer.key, 0xff, sizeof A::record.peer.key);
    assert(!a.load());
    auto& key = A::record.peer.key;
    for (size_t i = 0; i < sizeof key; ++i) key[i] = uint8_t(i);
    B::record = A::record;
    std::swap(B::record.peer.local, B::record.peer.remote);
    assert(a.load() && b.load() && stale.load());

    Cipher cipher;
    ChatCodec sender(a.peer(), cipher, a);
    ChatCodec receiver(b.peer(), cipher, b);
    ChatPacket first, reply;
    ChatText inbox = "previous";
    assert(!sender.seal(first, nullptr));
    for (const char* text : {"", "  ", "one\ntwo", "BAD\x7f", "12345678901234567890123456789"})
        assert(!sender.seal(first, text));
    const char* message = "1234567890123456789012345678";
    assert(sender.seal(first, message));
    assert(sizeof first == 64 && first.counter() == 1 && A::record.sent == 1);
    assert(first.source() == a.peer().local && first.destination() == b.peer().local);
    assert(std::memcmp(first.bytes + first.header + 1, message, 28));
#ifdef WOLFY_CHAT_MBEDTLS
    // Independent AES-256-GCM vector from Node's crypto.createCipheriv.
    const uint8_t expected[]{
        0x93, 0x5c, 0xef, 0x00, 0x89, 0x4c, 0x8d, 0x62, 0xa8, 0x23, 0xa9, 0x54,
        0xbd, 0xab, 0x9a, 0xd2, 0x55, 0xf1, 0x9f, 0x79, 0x6a, 0x0c, 0xce, 0xb8,
        0xc9, 0xaf, 0xf0, 0x06, 0xfd, 0x11, 0x14, 0xec, 0xc7, 0x33, 0x2f, 0x81,
        0xe5, 0x1a, 0x0a, 0xfa, 0x87, 0x22, 0x85, 0x15, 0x2e
    };
    static_assert(sizeof expected == ChatPacket::body + ChatPacket::tag);
    assert(!std::memcmp(first.bytes + first.header, expected, sizeof expected));
#endif
    assert(!sender.open(first, inbox));
    ChatPeer wrong = b.peer();
    wrong.key[0] ^= 1;
    ChatCodec stranger(wrong, cipher, b);
    assert(!stranger.open(first, inbox));
    for (size_t i = 0; i < sizeof first.bytes; ++i) {
        auto damaged = first;
        damaged.bytes[i] ^= 1;
        assert(!receiver.open(damaged, inbox));
    }
    assert(!std::strcmp(inbox, "previous") && B::record.received == 0);
    B::writeError = true;
    assert(!receiver.open(first, inbox) && b.failed() && !std::strcmp(inbox, "previous"));
    B::writeError = false;
    assert(b.load() && receiver.open(first, inbox));
    assert(!std::strcmp(inbox, message) && B::record.received == 1);
    assert(!receiver.open(first, inbox));
    b.clear();
    assert(!b.peer().valid() && b.load() && !receiver.open(first, inbox));

    assert(receiver.seal(reply, "Back") && reply.counter() == 1 && sender.open(reply, inbox));
    assert(!std::strcmp(inbox, "Back") && A::record.received == 1);
    ChatCodec old(stale.peer(), cipher, stale);
    assert(!old.seal(reply, "Again") && stale.failed() && !reply.validHeader());
    a.clear();
    assert(a.load() && sender.seal(reply, "Again") && reply.counter() == 2);
    assert(receiver.open(reply, inbox) && !receiver.open(first, inbox));

    // Even authenticated but noncanonical plaintext must not be delivered.
    uint8_t plain[ChatPacket::body]{1, 'X', 'Y'};
    reply.address(a.peer(), 3);
    assert(cipher.encrypt(a.peer().key, reply, plain) && !receiver.open(reply, inbox));
    plain[0] = 255;
    assert(cipher.encrypt(a.peer().key, reply, plain) && !receiver.open(reply, inbox));
    assert(!std::strcmp(inbox, "Again") && B::record.received == 2);
    A::readbackError = true;
    assert(!sender.seal(reply, "Lost") && !reply.validHeader() && a.failed());
    A::readbackError = false;
    assert(a.load() && sender.seal(reply, "Retry") && reply.counter() == 4);
    A::record.sent = UINT64_MAX;
    assert(a.load() && !sender.seal(reply, "Stop") && !reply.validHeader());
}

static void sessions() {
    constexpr ChatPolicy verified{ChatRegion::EU868, true, true};
    static_assert(!chatPolicy.permits(true) && !verified.permits(false));
    static_assert(!ChatPolicy{ChatRegion::None, true, true}.permits(true));
    static_assert(!ChatPolicy{ChatRegion::EU868, false, true}.permits(true));
    static_assert(!ChatPolicy{ChatRegion::EU868, true, false}.permits(true));
    struct {
        struct {
            int starts = 0, stops = 0, sends = 0;
            const char* error = nullptr;
            ChatRead result = ChatRead::Idle;
            const char* start(bool) { ++starts; return error; }
            bool stop() { ++stops; return true; }
            ChatRead receive(ChatText&) { return result; }
            bool local(bool, const char*, ChatText&) { assert(false); return false; }
            bool send(const char* text, bool antenna) {
                assert(antenna && !std::strcmp(text, "Ready"));
                ++sends;
                return true;
            }
        } chat;
    } devices;
    auto& link = devices.chat;
    ChatApp app(verified);
    uint32_t now = UINT32_MAX - 100;
    auto press = [&](int i) { app.update(now, i, devices, app.live() ? "Chat" : "Off"); };
    app.update(now, 1, devices, "Stopping");
    assert(!link.starts);
    link.error = "Pair unavailable";
    press(1);
    assert(!app.active() && link.stops == 1);
    link.error = nullptr;
    press(1);
    press(3);
    assert(!link.sends);
    press(0);
    press(3);
    press(3);
    assert(link.sends == 1);
    app.leave(devices);
    assert(!app.active() && !app.antenna());
    now += 1000;
    press(1);
    press(0);
    press(3);
    assert(link.sends == 1);
    now += 59000;
    press(3);
    assert(link.sends == 2);
    now += 1000;
    press(3);
    assert(!app.active() && link.sends == 2);
    press(1);
    link.result = ChatRead::Error;
    press(0);
    assert(!app.active() && !app.antenna());
}

int main() {
    packets();
    sessions();
}
