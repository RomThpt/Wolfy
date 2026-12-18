#include <cassert>
#include <map>
#include <string>
#include <vector>
#include "PairStore.h"

using namespace wolfy;

struct Port {
    std::string input, output;
    size_t readAt = 0;
    int available() const { return input.size() - readAt; }
    int read() { return uint8_t(input[readAt++]); }
    size_t write(const uint8_t* bytes, size_t count) {
        output.append(reinterpret_cast<const char*>(bytes), count);
        return count;
    }
};

static constexpr PairSerial::Challenge challenge{1, 2, 3, 4};
static const std::string token(reinterpret_cast<const char*>(challenge), sizeof challenge);

static std::string request(PairRole role, int pairByte = 8, int meshByte = 9) {
    std::string message = "KEY1" + token;
    message += char(role);
    // Two distinct little-endian IDs, including a high byte.
    message.append("\x03\x02\x01\x80\x04\x00\x00\x00", 8);
    if (role != PairRole::Relay) message.append(32, char(pairByte));
    if (role >= PairRole::MeshA) message.append(32, char(meshByte));
    const auto crc = theme::detail::crc32(reinterpret_cast<const uint8_t*>(message.data()), message.size());
    for (int i = 0; i < 4; ++i) message += char(crc >> (8 * i));
    return message;
}

static void handshake(PairSerial& serial, Port& port, const PairSerial::Challenge& secret = challenge) {
    serial.start(secret);
    port.input += "WP1\n";
    assert(serial.poll(port) == PairState::Receiving);
    assert(port.output.size() == 4 + sizeof secret && port.output.substr(0, 4) == "WP1!");
}

static void serialFlow() {
    for (auto role : {PairRole::ChatA, PairRole::ChatB, PairRole::MeshA, PairRole::MeshB, PairRole::Relay}) {
        PairSerial serial;
        Port port;
        handshake(serial, port);
        const auto frame = request(role);
        // Delivery can pause anywhere, including after the fixed header.
        for (size_t i = 0; i < frame.size() - 1; ++i) {
            port.input += frame[i];
            assert(serial.poll(port) == PairState::Receiving);
        }
        port.input += frame.back();
        assert(serial.poll(port) == PairState::Review && serial.role() == role);
        const auto& config = serial.config();
        if (role == PairRole::Relay) {
            assert(!config.chat.peer.valid() && config.mesh.role() == MeshRole::Relay);
        } else {
            const bool second = role == PairRole::ChatB || role == PairRole::MeshB;
            assert(config.chat.peer.local == (second ? 4u : 0x80010203u));
            assert(config.chat.peer.remote == (second ? 0x80010203u : 4u));
            assert(config.chat.peer.key[31] == 8 && !config.chat.sent && !config.chat.received);
            assert(config.mesh.role() == (role >= PairRole::MeshA ? MeshRole::Endpoint : MeshRole::Locked));
        }
        assert(serial.confirm(port));
        assert(serial.poll(port) == PairState::Confirmed);
        port.input += "GO1\n" + token;
        assert(serial.poll(port) == PairState::Approved);
        serial.finish(port, true);
        assert(port.output == "WP1!" + token + "REVIEW\nCONFIRM\nOK\n");
        assert(!config.chat.peer.valid() && config.mesh.role() == MeshRole::Locked);
        assert(serial.poll(port) == PairState::Idle);
    }
}

static void invalidRequests() {
    for (auto frame : {request(PairRole::MeshA, 8, 8), request(PairRole::ChatB, 0),
                       request(PairRole::Relay, 0, 255), request(PairRole::ChatA) + "x"}) {
        PairSerial serial;
        Port port;
        handshake(serial, port);
        port.input += frame;
        assert(serial.poll(port) == PairState::Failed);
        assert(!serial.config().chat.peer.valid() && serial.config().mesh.role() == MeshRole::Locked);
    }
    {
        PairSerial serial;
        Port port;
        const PairSerial::Challenge different{2, 3, 4};
        handshake(serial, port, different);
        port.input += request(PairRole::ChatA);
        assert(serial.poll(port) == PairState::Failed);
    }
    {
        PairSerial serial;
        Port port;
        handshake(serial, port);
        auto frame = request(PairRole::ChatA);
        frame.back() ^= 1;
        port.input += frame;
        assert(serial.poll(port) == PairState::Failed);
    }
    {
        PairSerial serial;
        Port port;
        handshake(serial, port);
        port.input += request(PairRole::ChatA);
        assert(serial.poll(port) == PairState::Review);
        port.input += "GO1\n" + token;
        assert(serial.poll(port) == PairState::Failed);
        assert(!serial.confirm(port));
    }
    {
        PairSerial serial;
        Port port;
        handshake(serial, port);
        port.input += request(PairRole::MeshB);
        assert(serial.poll(port) == PairState::Review && serial.confirm(port));
        serial.cancel(port);
        port.input += "GO1\n" + token;
        assert(serial.poll(port) == PairState::Idle && !serial.config().chat.peer.valid());
    }
}

struct Store {
    int& mutationsUntilFailure;
    std::map<std::string, std::vector<uint8_t>> values;

    PairRead read(const char* name, void* value, size_t count) const {
        const auto it = values.find(name);
        if (it == values.end()) return PairRead::Missing;
        if (it->second.size() != count) return PairRead::Invalid;
        std::memcpy(value, it->second.data(), count);
        return PairRead::Present;
    }

    bool erase(const char* name) {
        if (!mutationsUntilFailure--) return false;
        values.erase(name);
        return true;
    }

    bool write(const char* name, const void* value, size_t count) {
        if (!mutationsUntilFailure--) return false;
        const auto* start = static_cast<const uint8_t*>(value);
        values[name] = {start, start + count};
        return true;
    }
};

static void storageFlow() {
    PairSerial serial;
    Port port;
    handshake(serial, port);
    port.input += request(PairRole::MeshB);
    assert(serial.poll(port) == PairState::Review);
    const auto& config = serial.config();

    int remaining = 20;
    Store chat{remaining, {}}, mesh{remaining, {}};
    assert(PairStore::install(chat, mesh, config));
    ChatRecord installed;
    assert(chat.read("pair1", &installed, sizeof installed) == PairRead::Present);
    assert(installed.peer.local == 4 && installed.peer.remote == 0x80010203u);
    assert(!installed.sent && !installed.received);
    assert(mesh.values.at("route").size() == 41 && !mesh.values.count("seen"));
    installed.sent = 11;
    installed.received = 7;
    assert(chat.write("pair1", &installed, sizeof installed));
    assert(!PairStore::install(chat, mesh, config));
    assert(chat.read("pair1", &installed, sizeof installed) == PairRead::Present);
    assert(installed.sent == 11 && installed.received == 7);
    assert(PairStore::remove(chat, mesh) && chat.values.empty() && mesh.values.empty());
}

static void interruptedWrites() {
    PairSerial serial;
    Port port;
    handshake(serial, port);
    port.input += request(PairRole::MeshA);
    assert(serial.poll(port) == PairState::Review);
    const auto& config = serial.config();
    PairSerial relay;
    Port relayPort;
    handshake(relay, relayPort);
    relayPort.input += request(PairRole::Relay, 0, 7);
    assert(relay.poll(relayPort) == PairState::Review);

    for (int boundary = 0; boundary < 5; ++boundary) {
        int remaining = 20;
        Store chat{remaining, {}}, mesh{remaining, {}};
        assert(PairStore::install(chat, mesh, relay.config()));
        assert(mesh.values.at("seen").size() == 24);
        assert(mesh.values.at("seen")[3] == 0x80);
        for (size_t i = 8; i < 24; ++i) assert(!mesh.values.at("seen")[i]);
        remaining = boundary;
        assert(!PairStore::install(chat, mesh, config));
        assert(chat.values.empty());
        if (boundary > 0 && boundary < 4) assert(!mesh.values.count("route"));
        if (boundary == 4) assert(mesh.values.at("route")[0] == 1);
    }
}

int main() {
    serialFlow();
    invalidRequests();
    storageFlow();
    interruptedWrites();
}
