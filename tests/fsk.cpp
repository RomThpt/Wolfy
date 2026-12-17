#include <cassert>
#include "FskApp.h"

using namespace wolfy;

constexpr FskPolicy verified{FskRegion::EU868, true, true};
static_assert(!fskPolicy.permits(true));
static_assert(!FskPolicy{FskRegion::None, true, true}.permits(true));
static_assert(!FskPolicy{FskRegion::EU868, false, true}.permits(true));
static_assert(!FskPolicy{FskRegion::EU868, true, false}.permits(true));
static_assert(!verified.permits(false) && verified.permits(true));

struct Devices {
    struct {
        int starts = 0, stops = 0, sends = 0;
        bool startOk = true, stopOk = true, sendOk = true;
        FskRead result = FskRead::Idle;
        FskPacket incoming, outgoing;

        bool start() { ++starts; return startOk; }
        bool stop() { ++stops; return stopOk; }
        FskRead read(FskPacket& p) { p = incoming; return result; }
        bool send(const FskPacket& p, bool antenna) {
            assert(antenna);
            ++sends;
            outgoing = p;
            return sendOk;
        }
    } fsk;
};

static void framing() {
    auto packet = FskPacket::make(16, true, 0x9876, 255);
    assert(packet.sequence() == 0x9876 && packet.value() == 255);
    assert(packet.accepts(16, false, 0x9875));
    assert(!packet.accepts(16, true, 0));
    assert(!packet.accepts(16, false, 0x9876));
    assert(!packet.accepts(16, false, 0x9877));
    assert(!packet.accepts(15, false, 0));
    assert(!FskPacket::make(0, true, 1, 0).accepts(0, false, 0));
    assert(!FskPacket::make(17, true, 1, 0).accepts(17, false, 0));
    assert(!FskPacket::make(1, true, 0, 0).accepts(1, false, 0));
    for (auto& b : packet.bytes) {
        b ^= 1;
        assert(!packet.accepts(16, false, 0));
        b ^= 1;
    }
}

static void receiveOnly() {
    Devices devices;
    auto& link = devices.fsk;
    FskApp app;
    assert(!app.update(0, -1, devices, "Off") && !link.starts);
    assert(app.update(1, 0, devices, "BLE") && !link.starts);
    assert(app.update(2, 0, devices, "Off") && app.active());
    for (int i = 1; i < 6; ++i) app.update(i + 2, i, devices, "FSK");
    assert(!app.antenna() && !link.sends);
    link.result = FskRead::Received;
    link.incoming = FskPacket::make(1, true, 4, 17);
    assert(app.update(10, -1, devices, "FSK"));
    assert(app.received() == 4 && app.value() == 17);
    link.incoming = FskPacket::make(1, true, 3, 99);
    assert(!app.update(11, -1, devices, "FSK") && app.value() == 17);
    link.incoming = FskPacket::make(2, true, 5, 99);
    assert(!app.update(12, -1, devices, "FSK") && app.value() == 17);
    link.result = FskRead::Error;
    assert(app.update(13, 5, devices, "FSK"));
    assert(!app.active() && !app.received() && !app.value() && link.stops == 1);
    link.startOk = link.stopOk = false;
    assert(app.update(14, 0, devices, "Off") && app.stopping());
    app.leave(devices);
    app.retry(link);
    assert(app.stopping() && link.stops == 3);
    link.stopOk = true;
    app.retry(link);
    assert(!app.stopping());
}

static void exchange() {
    Devices a, b;
    FskApp sender{verified}, receiver;
    uint32_t t = UINT32_MAX - 100;
    auto press = [&](int i) { sender.update(++t, i, a, sender.active() ? "FSK" : "Off"); };
    press(2);
    press(0);
    press(5);
    assert(!a.fsk.sends);
    press(3);
    press(4);
    press(5);
    press(5);
    assert(sender.antenna() && a.fsk.sends == 1);
    receiver.update(0, 1, b, "Off");
    receiver.update(1, 2, b, "Off");
    receiver.update(2, 0, b, "Off");
    b.fsk.result = FskRead::Received;
    b.fsk.incoming = a.fsk.outgoing;
    assert(receiver.update(3, -1, b, "FSK") && receiver.value() == 1 && receiver.received() == 1);
    assert(!receiver.update(4, -1, b, "FSK"));
    sender.leave(a);
    assert(!sender.antenna());
    press(0);
    press(4);
    press(5);
    assert(a.fsk.sends == 1);
    t += 60000;
    press(5);
    assert(!sender.active() && !sender.antenna() && a.fsk.sends == 1);
    press(0);
    press(4);
    a.fsk.sendOk = false;
    press(5);
    assert(!sender.active() && !sender.antenna() && a.fsk.sends == 2);
}

int main() {
    framing();
    receiveOnly();
    exchange();
}
