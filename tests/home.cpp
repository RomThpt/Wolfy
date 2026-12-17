#include "HomeApp.h"
#include <cassert>
#include <string>

using namespace wolfy;

struct Port {
    std::string in, out;
    bool ok = true;
    bool available() const { return !in.empty(); }
    int read() {
        const char c = in.front();
        in.erase(0, 1);
        return c;
    }
    size_t print(const char* line) {
        out = line;
        return ok ? out.size() : 0;
    }
};

struct Devices {
    struct {
        Port port;
        HomeSerial serial;
        bool start(int command, const HomeReading& last) { return serial.start(port, command, last); }
        HomeResult poll(HomeReading& reading) { return serial.poll(port, reading); }
        void cancel() { serial.cancel(); }
    } home;
};

static void protocol() {
    HomeReading reading;
    HomeSerial usb;
    Port port;
    assert(!usb.start(port, 1, reading) && !usb.start(port, 3, reading));
    assert(usb.start(port, 0, reading));
    assert(port.out == "WH1 00000001 READ 00000000\n");
    port.in = "WH1 00000001 abcd9876 H 0 2";
    assert(usb.poll(port, reading) == HomeResult::Waiting);
    port.in = "1 C\n";
    assert(usb.poll(port, reading) == HomeResult::Received);
    assert(reading.profile == 'H' && reading.lamp == '0' && !std::strcmp(reading.sensor, "21 C"));
    assert(usb.start(port, 1, reading));
    assert(port.out == "WH1 00000002 ON abcd9876\n");
    usb.cancel();
    assert(usb.start(port, 2, reading));
    assert(port.out == "WH1 00000003 OFF abcd9876\n");
    port.in = "WH1 00000002 01234567 H 1 21 C\n";
    assert(usb.poll(port, reading) == HomeResult::Invalid);
    for (const char* body : {"00000000 H 0 NA\n", "abcdefg0 H 1 NA\n", "12345678 X 0 NA\n",
                             "abcd5678 Z - NA\n", "abcde123 T 1 12345678901234567\n",
                             "00000000 H - \r\n", "12\n"}) {
        HomeSerial invalid;
        assert(invalid.start(port, 0, reading));
        port.in = std::string("WH1 00000001 ") + body;
        assert(invalid.poll(port, reading) == HomeResult::Invalid);
    }
    port.ok = false;
    assert(!usb.start(port, 0, reading));
}

int main() {
    protocol();
    HomeApp app;
    Devices devices;
    auto& port = devices.home.port;
    constexpr uint32_t start = UINT32_MAX - 100u;
    auto press = [&](uint32_t t, int control = -1) {
        return app.update(start + t, control, devices, "Off");
    };
    assert(!press(0) && !press(1, 1) && port.out.empty());
    assert(press(2, 0) && app.active());
    port.in = "WH1 00000001 12345678 Z 1 0123456789abcdef\n";
    assert(press(3, 2) && app.ready() && !app.active()); // Same-poll Off ignored.
    assert(press(4, 2) && !app.ready() && app.active());
    assert(port.out == "WH1 00000002 OFF 12345678\n");
    port.in = "WH1 00000002 00000000 Z - NA\n";
    assert(press(5) && !app.ready() && !press(6, 1));
    assert(press(7, 0) && press(8, 0) && !app.active());
    assert(press(9, 0) && !press(6008) && press(6009, 1) && !app.active());
    assert(press(6010, 0));
    port.in = "WH1 00000005 12345678 T 0 46%\n";
    assert(press(6011) && app.ready());
    assert(press(16011, 1) && !app.active() && !app.ready());
    assert(press(16012, 0));
    app.leave(devices);
    assert(!app.active() && !app.ready());
    port.ok = false;
    assert(press(16013, 0) && !app.active() && !app.ready());
}
