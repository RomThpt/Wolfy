#include <cassert>
#include "LoRaWanApp.h"

using namespace wolfy;

struct Storage {
    uint8_t bytes[13]{};
    bool readable = true, writable = true, corrupt = false;
    size_t size = sizeof bytes;
    size_t getBytesLength(const char*) const { return size; }
    size_t getBytes(const char*, void* data, size_t count) const {
        assert(count == sizeof bytes);
        if (!readable) return 0;
        std::memcpy(data, bytes, count);
        return count;
    }
    size_t putBytes(const char*, const void* data, size_t count) {
        assert(count == sizeof bytes);
        if (!writable) return 0;
        std::memcpy(bytes, data, count);
        if (corrupt) bytes[9] ^= 1;
        return count;
    }
};

static void counters() {
    Storage store;
    WanProfile p{};
    WanCounters counters;
    assert(!p.valid() && !counters.load(store, p));
    std::memcpy(p.bytes, "EU1", 3);
    p.bytes[18] = 9;
    assert(!p.valid());
    p.bytes[19] = 1; // Synthetic nonzero byte, never used with a radio.
    assert(p.valid() && p.devEui() == 9 && !p.joinEui());
    assert(!counters.load(store, p)); // Foreign DevEUI.
    store.bytes[7] = 9;
    p.bytes[0] = 'X';
    assert(!counters.load(store, p));
    p.bytes[0] = 'E';
    store.size = 12;
    assert(!counters.load(store, p));
    store.size = 13;
    store.readable = false;
    assert(!counters.load(store, p));
    store.readable = true;
    assert(counters.load(store, p) && counters.next() == 0);
    store.writable = false;
    assert(!counters.reserve(store));
    store.writable = true;
    assert(counters.reserve(store) && counters.next() == 1);
    // Power loss after reserving but before completing the join.
    WanCounters restart;
    assert(restart.load(store, p) && restart.next() == 1);
    assert(restart.reserve(store));
    assert(!counters.recordJoin(store, 42)); // Reject stale writes.
    assert(restart.recordJoin(store, 0xabcdef));
    assert(counters.load(store, p) && counters.next() == 2 && counters.lastJoin() == 0xabcdef);
    assert(!counters.recordJoin(store, 0x1000000));
    store.corrupt = true;
    assert(!counters.reserve(store));
    store.corrupt = false;
    store.bytes[8] = 0xff;
    store.bytes[9] = 0xfe;
    assert(counters.load(store, p) && counters.next() == 65534);
    assert(counters.reserve(store) && !counters.reserve(store));
    assert(!restart.load(store, p));
}

struct Devices {
    struct {
        bool approved = false, slot = false, joinOk = true, sendOk = true, stopOk = true;
        int joins = 0, sends = 0, stops = 0;
        WanPayload payload;
        WanResult result = WanResult::Pending;
        bool enabled() const { return approved; }
        bool ready() const { return slot; }
        bool join() { ++joins; return joinOk; }
        bool send(WanPayload p) { ++sends; payload = p; return sendOk; }
        WanResult poll() const { return result; }
        bool stop() { ++stops; return stopOk; }
    } wan;
};

static void session() {
    using State = LoRaWanApp::State;
    LoRaWanApp app;
    Devices d;
    auto& link = d.wan;
    uint32_t now = UINT32_MAX - 100;
    auto tick = [&](int press, const char* status = "Off") { app.update(++now, press, d, status); };
    tick(-1);
    tick(0);
    tick(1);
    tick(2);
    assert(app.state() == State::Idle && !link.joins && !link.sends);
    link.approved = true;
    tick(0, "FSK");
    tick(1);
    assert(!link.joins);
    tick(0);
    tick(2);
    assert(app.state() == State::Armed && !link.joins);
    tick(1);
    tick(2);
    assert(app.state() == State::Joining && link.joins == 1 && !link.sends);
    link.result = WanResult::Joined;
    tick(2);
    assert(app.state() == State::Joined && !link.sends);
    tick(2);
    assert(!link.sends);
    app.setBattery(83);
    tick(2);
    assert(!link.sends && app.active());
    link.slot = true;
    tick(2);
    assert(app.state() == State::Sending && link.sends == 1);
    assert(link.payload.bytes[0] == 1 && link.payload.bytes[1] == 83);
    link.result = WanResult::Sent;
    tick(2);
    assert(!app.active() && link.sends == 1 && link.stops == 1);
    tick(0);
    tick(1);
    link.stopOk = false;
    now += 60000;
    tick(1);
    assert(!app.active() && app.stopping());
    app.leave(d);
    app.retry(link);
    assert(app.stopping());
    link.stopOk = true;
    app.retry(link);
    assert(!app.stopping());
    for (auto error : {WanResult::Storage, WanResult::Failed}) {
        link.result = error;
        tick(0);
        tick(1);
        tick(2);
        assert(!app.active() && link.sends == 1);
    }
    tick(0);
    tick(1);
    tick(0);
    assert(!app.active() && link.sends == 1);
    link.joinOk = false;
    tick(0);
    tick(1);
    assert(!app.active());
}

int main() {
    counters();
    session();
    WanPayload p;
    assert(!p.encode(-1) && !p.encode(101));
    assert(p.encode(0) && !p.bytes[1]);
    assert(p.encode(100) && p.bytes[1] == 100);
}
