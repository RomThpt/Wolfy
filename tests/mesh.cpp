#include <cassert>
#include "MeshApp.h"
#ifdef WOLFY_MESH_MBEDTLS
#include "ChatCrypto.h"
#include "MeshCrypto.h"
#endif

using namespace wolfy;

static_assert(!meshPolicy.permits(true));
static_assert(MeshApp::descriptor.valid());

// Boundary fakes keep transcripts instead of implementing cryptography.
struct Auth {
    uint8_t known[12][MeshFrame::authenticated]{};
    unsigned used = 0;
    bool sign(const uint8_t* bytes, size_t count, uint8_t* tag) {
        assert(count == MeshFrame::authenticated && used < 12);
        std::memcpy(known[used], bytes, count);
        std::memset(tag, ++used, 16);
        return true;
    }
    bool verify(const uint8_t* bytes, size_t count, const uint8_t* tag) {
        if (!tag[0] || tag[0] > used) return false;
        for (int i = 1; i < 16; ++i) if (tag[i] != tag[0]) return false;
        return !std::memcmp(known[tag[0] - 1], bytes, count);
    }
};
struct Cipher {
    ChatPacket saved;
    uint8_t data[ChatPacket::body]{};
    bool encrypt(const uint8_t*, ChatPacket& p, const uint8_t* plain) {
        std::memcpy(data, plain, sizeof data);
        saved = p;
        return true;
    }
    bool decrypt(const uint8_t*, const ChatPacket& p, uint8_t* plain) {
        if (std::memcmp(p.bytes, saved.bytes, sizeof p.bytes)) return false;
        std::memcpy(plain, data, sizeof data);
        return true;
    }
};
struct Endpoint {
    uint64_t sent = 0, received = 0;
    bool next(uint64_t& n) { n = ++sent; return true; }
    bool accept(uint64_t n) {
        if (n <= received) return false;
        received = n;
        return true;
    }
};
struct Storage {
    uint8_t bytes[24]{1, 0, 0, 0, 2};
    bool writes = true, corrupt = false;
    size_t size = sizeof bytes;
    size_t getBytesLength(const char*) const { return size; }
    size_t getBytes(const char*, void* data, size_t count) const {
        assert(count == sizeof bytes);
        std::memcpy(data, bytes, count);
        return count;
    }
    size_t putBytes(const char*, const void* data, size_t count) {
        if (!writes) return 0;
        std::memcpy(bytes, data, count);
        if (corrupt) bytes[8] ^= 1;
        return count;
    }
};
static MeshProfile route() {
    MeshProfile p;
    p.bytes[0] = 2;
    p.bytes[1] = 1;
    p.bytes[5] = 2;
    p.bytes[9] = 3;
    return p;
}

static void delivery() {
    const auto profile = route();
    Auth auth;
    Cipher cipher;
    Endpoint a, b;
    ChatPeer sender{1, 2, {1}}, recipient{2, 1, {1}};
    ChatCodec source(sender, cipher, a), destination(recipient, cipher, b);
    ChatPacket packet;
    MeshFrame frame;
    assert(source.seal(packet, "Meet at base"));
    assert(!frame.wrap(packet, 3, auth));
    assert(frame.wrap(packet, 1, auth));
    const auto copy = frame;

    Storage storage;
    MeshRelay relay;
    assert(relay.load(storage, profile));
    for (auto& byte : frame.bytes) {
        byte ^= 1;
        assert(relay.forward(frame, profile, auth, storage) == MeshResult::Idle);
        byte ^= 1;
    }
    Auth unrelated;
    assert(relay.forward(frame, profile, unrelated, storage) == MeshResult::Idle);
    assert(relay.forward(frame, profile, auth, storage) == MeshResult::Forwarded);
    assert(!frame.hops());
    assert(!std::memcmp(copy.bytes + 2, frame.bytes + 2, sizeof packet.bytes));
    ChatPacket received;
    ChatText text{};
    assert(frame.unwrap(received, auth));
    assert(destination.open(received, text) && !std::strcmp(text, "Meet at base"));
    assert(!destination.open(received, text));

    MeshRelay reboot;
    assert(reboot.load(storage, profile));
    frame = copy;
    assert(reboot.forward(frame, profile, auth, storage) == MeshResult::Idle);
    assert(destination.seal(packet, "OK"));
    assert(frame.wrap(packet, 2, auth));
    assert(reboot.forward(frame, profile, auth, storage) == MeshResult::Forwarded);
    assert(frame.hops() == 1);
    Storage second;
    MeshRelay other;
    assert(other.load(second, profile));
    assert(other.forward(frame, profile, auth, second) == MeshResult::Forwarded);
    assert(!frame.hops() && frame.unwrap(received, auth));
    assert(source.open(received, text) && !std::strcmp(text, "OK"));
    Storage third;
    MeshRelay last;
    assert(last.load(third, profile));
    assert(last.forward(frame, profile, auth, third) == MeshResult::Idle);
}

#ifdef WOLFY_MESH_MBEDTLS
static void encryptedDelivery() {
    const ChatPeer sender{1, 2, {1}}, recipient{2, 1, {1}};
    ChatAes cipher;
    Endpoint a, b;
    ChatCodec source(sender, cipher, a), destination(recipient, cipher, b);
    auto alice = route();
    alice.bytes[0] = 1;
    const auto bob = alice;
    const auto relayProfile = route();
    auto unowned = relayProfile;
    unowned.bytes[9] = 4;
    MeshAuth sourceAuth(alice), relayAuth(relayProfile), destAuth(bob), wrongAuth(unowned);
    ChatPacket packet;
    MeshFrame frame;
    assert(source.seal(packet, "Meet at base") && frame.wrap(packet, 2, sourceAuth));
    Storage storage;
    MeshRelay relay;
    assert(relay.load(storage, relayProfile));
    assert(relay.forward(frame, relayProfile, wrongAuth, storage) == MeshResult::Idle);
    ++frame.bytes[MeshFrame::authenticated];
    assert(relay.forward(frame, relayProfile, relayAuth, storage) == MeshResult::Idle);
    --frame.bytes[MeshFrame::authenticated];
    assert(relay.forward(frame, relayProfile, relayAuth, storage) == MeshResult::Forwarded);
    ChatPacket received;
    ChatText text{};
    assert(frame.hops() == 1 && frame.unwrap(received, destAuth));
    assert(destination.open(received, text) && !std::strcmp(text, "Meet at base"));
    assert(!destination.open(received, text));
}
#endif

static void limits() {
    Auth auth;
    MeshRelay relay;
    Storage storage;
    auto p = route();
    storage.size = 23;
    assert(!relay.load(storage, p));
    storage.size = 24;
    p.bytes[5] = 3;
    assert(!relay.load(storage, p));
    p = route();
    assert(relay.load(storage, p));
    ChatPacket packet;
    MeshFrame frame;
    packet.address({1, 3, {1}}, 1);
    assert(frame.wrap(packet, 1, auth));
    assert(relay.forward(frame, p, auth, storage) == MeshResult::Idle);
    packet.address({1, 2, {1}}, 7);
    assert(frame.wrap(packet, 1, auth));
    storage.writes = false;
    assert(relay.forward(frame, p, auth, storage) == MeshResult::Error);
    assert(relay.load(storage, p));
    storage.writes = storage.corrupt = true;
    assert(relay.forward(frame, p, auth, storage) == MeshResult::Error);
    assert(relay.load(storage, p));
    ++storage.bytes[8];
    packet.address({1, 2, {1}}, 9);
    assert(frame.wrap(packet, 1, auth));
    assert(relay.forward(frame, p, auth, storage) == MeshResult::Error);
    p.bytes[0] = 1;
    assert(p.role() == MeshRole::Endpoint && !relay.load(storage, p));
    p.bytes[9] = 0;
    assert(p.role() == MeshRole::Locked);
    p.clear();
    assert(p.role() == MeshRole::Locked);
}

static void session() {
    MeshApp app;
    struct {
        struct {
            int starts = 0, reads = 0, sends = 0, stops = 0;
            bool stopOk = true;
            MeshRole role = MeshRole::Locked;
            MeshRole arm() const { return role; }
            bool start() { ++starts; return true; }
            bool stop() { ++stops; return stopOk; }
            bool send(const char*) { ++sends; return true; }
            bool demo(const char* text, ChatText& recipient) {
                std::strcpy(recipient, text);
                return true;
            }
            MeshResult receive(ChatText&) {
                ++reads;
                return role == MeshRole::Relay ? MeshResult::Forwarded : MeshResult::Idle;
            }
        } mesh;
    } devices;
    auto& link = devices.mesh;
    uint32_t now = UINT32_MAX - 100;
    auto tick = [&](int control) {
        app.update(++now, control, devices, app.active() ? "Mesh" : "Off");
    };
    tick(-1);
    tick(0);
    tick(1);
    assert(app.role() == MeshRole::Demo && app.active() && !app.live());
    tick(3);
    tick(0);
    assert(!app.active() && !link.starts && !link.reads && !link.sends && !link.stops);
    link.role = MeshRole::Relay;
    tick(0);
    tick(-1);
    assert(!link.starts);
    tick(1);
    assert(link.starts == 1 && !link.reads);
    tick(-1);
    tick(3);
    assert(link.reads == 1 && !link.sends);
    app.leave(devices);
    tick(0);
    tick(1);
    tick(-1);
    assert(link.reads == 1); // Cooldown survives exit and re-entry.
    now += 60000;
    tick(1);
    assert(!app.active() && link.reads == 1);
    link.role = MeshRole::Endpoint;
    tick(0);
    tick(1);
    tick(2);
    tick(3);
    tick(3);
    assert(link.sends == 1);
    link.stopOk = false;
    app.leave(devices);
    assert(!app.active() && app.stopping());
    link.stopOk = true;
    app.retry(link);
    assert(!app.stopping());
}

int main() {
    delivery();
#ifdef WOLFY_MESH_MBEDTLS
    encryptedDelivery();
#endif
    limits();
    session();
}
