#include "PortsView.h"

#include <cassert>
#include <string>
#include <vector>

using namespace wolfy;

struct Fake {
    std::vector<uint8_t> probes;
    std::vector<std::string> lines;
    int groveReads = 0, hatReads = 0, gaugeReads = 0;
    bool connected = false, fault = false, accessories = false;
    std::optional<int> bits = 1;
    struct Pair { std::optional<int> d2, d3; };
    Pair raw{0, 4095};
    std::optional<int> current = -123;

    uint8_t probe(uint8_t address) {
        probes.push_back(address);
        if (fault) return 5;
        return accessories && (address == 0x08 || address == 0x77) ? 0 : 2;
    }

    bool read(uint8_t address, uint8_t reg, uint8_t* bytes, size_t count) {
        assert(address == 0x55 && reg == 0x0C && count == 2);
        ++gaugeReads;
        if (!current) return false;
        bytes[0] = uint8_t(*current);
        bytes[1] = uint8_t(uint16_t(*current) >> 8);
        return true;
    }

    std::optional<int> grove() { ++groveReads; return bits; }
    Pair hat() { ++hatReads; return raw; }
    bool send(const char* line, int size) {
        lines.emplace_back(line, size);
        return connected;
    }
};

static void scans() {
    Fake device;
    Ports p;
    for (bool present : {false, true}) {
        device.accessories = present;
        device.probes.clear();
        assert(p.update(0, 0, device));
        assert(std::string(p.qwiic()) == "Scanning");
        for (int i = 1; i < 105; ++i) {
            assert(device.probes.size() == size_t(i));
            assert(p.update(i, -1, device) == (i == 104));
        }
        assert(!p.update(105, -1, device));
        std::vector<uint8_t> expected;
        for (int address = 8; address <= 119; ++address) {
            switch (address) {
            case 0x38: case 0x43: case 0x44: case 0x49: case 0x55: case 0x68: case 0x69: break;
            default: expected.push_back(address);
            }
        }
        assert(device.probes == expected);
        assert(std::string(p.qwiic()) == (present ? "0x08 +1 more" : "None found"));
    }
    device.fault = true;
    assert(p.update(200, 0, device));
    assert(std::string(p.qwiic()) == "Bus error");
    assert(!p.update(201, -1, device));
    assert(device.gaugeReads == 3 && !device.groveReads && !device.hatReads && device.lines.empty());
}

static void samples() {
    Fake device;
    Ports p;
    assert(!p.update(0, -1, device));
    assert(!device.gaugeReads && !device.hatReads && !device.groveReads && device.probes.empty());
    assert(p.update(1, 1, device));
    assert(!device.hatReads && std::string(p.grove()) == "IO0 1  IO1 0");
    assert(std::string(p.current()) == "-123");
    device.current.reset();
    assert(p.update(2, 2, device));
    assert(device.groveReads == 1 && std::string(p.hat()) == "0 / 4095");
    assert(std::string(p.current()) == "-");
    device.raw.d3.reset();
    device.current = 0;
    assert(p.update(3, 2, device));
    assert(std::string(p.hat()) == "0 / -" && std::string(p.current()) == "0");
    device.bits.reset();
    assert(p.update(4, 1, device));
    assert(std::string(p.grove()) == "Read error");
    assert(device.lines.empty() && device.probes.empty());
}

static void telemetry() {
    Fake device;
    Ports p;
    const uint32_t start = UINT32_MAX - 100;
    assert(p.update(start, 3, device));
    assert(device.lines.size() == 1 && std::string(p.usb()) == "Wait");
    assert(!p.update(start + 999, -1, device));
    device.connected = true;
    assert(p.update(start + 1000, -1, device));
    assert(device.lines.size() == 2 && std::string(p.usb()) == "On");
    assert(device.lines.back() == "Grove IO0 1  IO1 0, HAT D2/D3 0 / 4095, -123 mA\n");
    assert(device.gaugeReads == 2 && device.groveReads == 2 && device.hatReads == 2);
    assert(p.update(start + 2000, 3, device));
    assert(!p.update(start + 4000, -1, device));
    assert(device.lines.size() == 2 && std::string(p.usb()) == "Off");
    assert(p.update(5000, 3, device));
    assert(p.update(5001, 0, device));
    p.exit();
    assert(!p.update(7000, -1, device));
    assert(device.lines.size() == 3 && device.probes.size() == 1);
    assert(std::string(p.usb()) == "Off" && std::string(p.current()) == "-");
}

struct Canvas {
    float scale = 1;
    int labels = 0;
    void fillRoundRect(int, int, int, int, int, uint16_t) {}
    void setTextSize(float size) { scale = size; }
    void setTextColor(uint16_t) {}
    void drawString(const char* label, int x, int y) {
        assert(labels < 8);
        const auto r = layout::remote[labels++ / 2];
        assert(r.contains(x, y));
        assert(r.contains(x + int(std::strlen(label) * 6 * scale) - 1, y + int(8 * scale) - 1));
    }
};

static void view() {
    Fake device;
    Ports p;
    device.current = -32768;
    device.raw = {4095, 4095};
    device.accessories = true;
    p.update(0, 0, device);
    for (int i = 1; i < 105; ++i) p.update(i, -1, device);
    p.update(106, 3, device);
    Canvas canvas;
    ui::ports(canvas, 3, p);
    assert(canvas.labels == 8);
    assert(std::string(p.current()) == "-32768");
}

int main() {
    scans();
    samples();
    telemetry();
    view();
}
