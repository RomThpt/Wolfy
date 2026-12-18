#include <cassert>
#include <cstring>
#include <iterator>
#include "MeshtasticApp.h"

using namespace wolfy;

// Data serialized by Meshtastic Python 2.7.11 and encrypted with OpenSSL.
constexpr uint8_t outgoing[]{
    0xff, 0xff, 0xff, 0xff, 0x42, 0xff, 0xee, 0xdd, 0xcd, 0xab, 0x34, 0x12, 0x00, 0x08, 0x00, 0x42,
    0x84, 0x8c, 0x49, 0x72, 0xfd, 0x3b, 0x02, 0x41, 0x11, 0xf9, 0x4f, 0x82, 0x3a, 0x0d, 0x80, 0x49,
    0xb6, 0x92, 0xab, 0xa6, 0xd4, 0xa4, 0x7e, 0xc7, 0xae
};
constexpr uint8_t incoming[]{
    0xff, 0xff, 0xff, 0xff, 0xd9, 0xcc, 0xbb, 0xaa, 0x00, 0xfe, 0xca, 0x42, 0x62, 0x08, 0x00, 0x61,
    0x4a, 0xd6, 0x01, 0xbc, 0x26, 0xf4, 0x20, 0x6b, 0x86, 0x06, 0xcd, 0xdb, 0x2b, 0xb7, 0xb3, 0x84,
    0xaa, 0x06, 0x99, 0xf6, 0x8f, 0xbe, 0xbc, 0x7c, 0x4b
};

// Fixed independent keystream checks the key, byte order, nonce gaps, frame
// layout and serialization without adding a host crypto build dependency.
struct ReferenceCipher {
    bool inbound;

    bool operator()(const uint8_t* key, const uint8_t* counter, uint8_t* bytes, size_t count) const {
        constexpr uint8_t psk[]{
            0xd4, 0xf1, 0xbb, 0x3a, 0x20, 0x29, 0x07, 0x59, 0xf0, 0xbc, 0xff, 0xab, 0xcf, 0x4e, 0x69, 0x01
        };
        constexpr uint8_t txCounter[]{0xcd, 0xab, 0x34, 0x12, 0, 0, 0, 0, 0x42, 0xff, 0xee, 0xdd, 0, 0, 0, 0};
        constexpr uint8_t rxCounter[]{0x00, 0xfe, 0xca, 0x42, 0, 0, 0, 0, 0xd9, 0xcc, 0xbb, 0xaa, 0, 0, 0, 0};
        constexpr uint8_t txStream[]{
            0x8c, 0x8d, 0x5b, 0x61, 0xaa, 0x74, 0x4e, 0x07, 0x48, 0xd9, 0x03, 0xcd, 0x74, 0x4a, 0xc6, 0x08,
            0xe5, 0xc6, 0x8b, 0xf2, 0x91, 0xf7, 0x2a, 0x8f, 0xae
        };
        constexpr uint8_t rxStream[]{
            0x42, 0xd7, 0x13, 0xb2, 0x64, 0x9b, 0x4e, 0x01, 0xe9, 0x73, 0xbf, 0xf7, 0x0b, 0xfb, 0xca, 0xeb,
            0xc4, 0x27, 0xa4, 0x36, 0x70, 0xbe, 0xbc, 0x34, 0x4b
        };
        assert(!std::memcmp(key, psk, sizeof psk));
        assert(!std::memcmp(counter, inbound ? rxCounter : txCounter, sizeof txCounter));
        assert(count <= sizeof rxStream && count <= sizeof txStream);
        const auto* stream = inbound ? rxStream : txStream;
        for (size_t i = 0; i < count; ++i) bytes[i] ^= stream[i];
        return true;
    }
};

void protocol() {
    ReferenceCipher tx{false}, rx{true};
    MeshtasticFrame frame;
    assert(frame.encode("WOLFY LONGFAST TEST", 0xddeeff42, 0x1234abcd, tx));
    assert(frame.size == sizeof outgoing && !std::memcmp(frame.bytes, outgoing, frame.size));
    assert(!frame.encode("", 0xddeeff42, 0x1234abcd, tx));
    assert(!frame.encode("  ", 0xddeeff42, 0x1234abcd, tx));
    assert(!frame.encode("012345678901234567890123456789012", 0xddeeff42, 0x1234abcd, tx));
    assert(!frame.encode("A", 9, 1, tx));

    frame.size = sizeof incoming;
    std::memcpy(frame.bytes, incoming, frame.size);
    MeshtasticText message;
    assert(frame.decode(message, rx));
    assert(!std::strcmp(message.text, "Bonjour, Lyon!"));
    assert(message.sender == 0xaabbccd9 && message.id == 0x42cafe00);

    // Private destination, wrong channel, other port and truncated Data.
    std::memcpy(frame.bytes, incoming, frame.size);
    frame.bytes[0] = 4;
    assert(!frame.decode(message, rx));
    frame.bytes[0] = 0xff;
    frame.bytes[13] = 0xa6;
    assert(!frame.decode(message, rx));
    frame.bytes[13] = 8;
    frame.bytes[17] ^= 1 ^ 3;
    assert(!frame.decode(message, rx));
    std::memcpy(frame.bytes, incoming, frame.size);
    frame.size -= 1;
    assert(!frame.decode(message, rx));
    assert(!std::strcmp(message.text, "Bonjour, Lyon!"));
}

void protobufBounds() {
    auto identity = [](const uint8_t*, uint8_t*, uint8_t*, size_t) { return true; };
    MeshtasticFrame frame;
    assert(frame.encode("A", 100, 1, identity));
    // Payload precedes port and uses a two-byte length. Include UTF-8,
    // and a line break in the full-length payload.
    auto* body = frame.bytes + frame.header;
    body[0] = 0x12;
    body[1] = 0xe9;
    body[2] = 0x01;
    std::memset(body + 3, 'A', MeshtasticText::limit);
    body[3] = 0xc3;
    body[4] = 0xa9;
    body[5] = '\n';
    body[236] = 0x08;
    body[237] = 0x01;
    frame.size = frame.header + 238;
    MeshtasticText message;
    assert(frame.decode(message, identity));
    assert(std::strlen(message.text) == MeshtasticText::limit - 1);
    assert(message.text[0] == '?' && message.text[1] == ' ' && message.text[2] == 'A');
    body[4] = 'A';
    assert(!frame.decode(message, identity));
    body[3] = 'A';
    body[1] = 0xf9;
    assert(!frame.decode(message, identity));

    const uint8_t optional[]{0x12, 1, 'A', 0x59, 1, 2, 3, 4, 5, 6, 7, 8, 0x08, 0x01};
    std::memcpy(body, optional, sizeof optional);
    frame.size = frame.header + sizeof optional;
    assert(frame.decode(message, identity));
    body[3] |= 6; // Invalid wire type.
    assert(!frame.decode(message, identity));
    frame.size = MeshtasticFrame::capacity + 1;
    assert(!frame.decode(message, identity));
}

void lifecycle() {
    struct Devices {
        struct Link {
            bool listen = false, tx = false, stopOk = false;
            int starts = 0, sends = 0, stops = 0;
            MeshtasticSend result = MeshtasticSend::Airtime;
            MeshtasticEvent event = MeshtasticEvent::Idle;
            bool canListen() const { return listen; }
            bool canSend() const { return tx; }
            bool start() { ++starts; return true; }
            bool stop() { ++stops; return stopOk; }
            MeshtasticEvent poll(MeshtasticText& text) const {
                if (event == MeshtasticEvent::Received) std::strcpy(text.text, "BONJOUR");
                return event;
            }
            MeshtasticSend send(const char* text) {
                ++sends;
                assert(!std::strcmp(text, "Ready"));
                return result;
            }
        } meshtastic;
    } devices;
    auto& link = devices.meshtastic;
    MeshtasticApp app;
    assert(!app.update(0, -1, devices, "Off") && !link.starts);
    app.update(1, 0, devices, "Off");
    assert(!link.starts);
    link.listen = true;
    app.update(2, 0, devices, "BLE");
    assert(!link.starts);
    app.update(3, 0, devices, "Off");
    assert(app.active() && link.starts == 1);
    app.update(4, 2, devices, "Meshtastic");
    app.update(5, 3, devices, "Meshtastic");
    assert(!link.sends);
    link.stopOk = true;
    app.leave(devices);
    assert(!app.active() && link.stops == 1);

    link.tx = true;
    app.update(6, 0, devices, "Off");
    link.event = MeshtasticEvent::Received;
    app.update(7, -1, devices, "Meshtastic");
    link.event = MeshtasticEvent::Idle;
    app.update(8, 3, devices, "Meshtastic");
    assert(!link.sends); // The prior draft was erased.
    app.update(9, 2, devices, "Meshtastic");
    app.update(10, -1, devices, "Meshtastic");
    assert(!link.sends);
    app.update(11, 3, devices, "Meshtastic");
    assert(link.sends == 1 && !app.sending() && app.active());
    link.result = MeshtasticSend::Started;
    app.update(12, 3, devices, "Meshtastic");
    assert(link.sends == 2 && app.sending());
    app.update(13, 3, devices, "Meshtastic");
    link.event = MeshtasticEvent::Sent;
    app.update(14, 3, devices, "Meshtastic");
    assert(link.sends == 2 && !app.sending());
    link.stopOk = false;
    app.update(60006, -1, devices, "Meshtastic");
    assert(!app.active() && app.stopping() && link.stops == 2);
    assert(!app.update(60007, 0, devices, "Stopping"));
    app.retry(link);
    assert(app.stopping());
    link.stopOk = true;
    app.retry(link);
    assert(!app.stopping() && link.starts == 2 && link.stops == 4);
}

int main() {
    protocol();
    protobufBounds();
    lifecycle();
}
