#include "RadioView.h"
#include "LoRaReceiver.h"

#include <cassert>
#include <string>
#include <vector>

using namespace wolfy;

struct Device {
    RadioMode mode = RadioMode::Off;
    bool failStart = false, failRead = false, failStop = false;
    int starts = 0, reads = 0, stops = 0;
    int dbm = -128, channel = -1;
    bool failChannel = false;

    bool setChannel(int next) {
        assert(mode == RadioMode::Ieee && next >= 11 && next <= 26);
        channel = next;
        return !failChannel;
    }

    const char* loraError() const { return failStart ? "TCXO failed" : failRead ? "RSSI failed" : ""; }

    bool start(RadioMode next) {
        assert(mode == RadioMode::Off && next != RadioMode::Off);
        mode = next;
        ++starts;
        return !failStart;
    }

    bool read(int& value) {
        assert(mode != RadioMode::Off);
        ++reads;
        value = dbm;
        return !failRead;
    }

    bool stop() {
        assert(mode != RadioMode::Off);
        ++stops;
        if (!failStop) mode = RadioMode::Off;
        return !failStop;
    }
};

struct Canvas {
    float scale = 1;
    std::string labels;
    void setTextSize(float size) { scale = size; }
    void setTextColor(uint16_t) {}
    void fillRect(int x, int y, int w, int h, uint16_t) {
        assert(x >= 4 && x + w <= 166 && y >= 35 && y + h <= 131);
    }
    void fillRoundRect(int, int, int, int, int, uint16_t) {}
    void drawString(const char* label, int x, int y) {
        assert(y >= 32 && y + 8 * scale <= 135);
        assert(x >= 4 && x + 6 * scale * std::strlen(label) <= (x < 170 ? 166 : 236));
        labels += label;
    }
};

static bool shows(const Radios& app, const char* text) {
    Canvas c;
    ui::radios(c, 1, app);
    return c.labels.find(text) != std::string::npos;
}

// Emulate the expander and SPI at transaction boundaries. The byte shifted
// out during a write is deliberately stale. Only GetStatus has the result.
struct Bus {
    using Bytes = std::vector<uint8_t>;
    std::vector<Bytes> frames;
    std::vector<Bytes> pinsWritten;
    int now = 0, readyAt = 0, failPin = -1;
    bool online = true, selected = false;
    uint8_t faultCommand = 0, faultStatus = 0x28, stuckAfter = 0;
    uint8_t sampleStatus = 0x54;
    uint16_t errors = 0;

    bool prepare() { return online; }
    bool pins(uint8_t reg, uint8_t bits) {
        pinsWritten.push_back({reg, bits});
        if (reg == 5 && bits == 0x80) assert(now >= 100);
        if (reg == 5 && bits == 0xe0) assert(now >= 200);
        return int(pinsWritten.size()) != failPin;
    }
    void waitMs(int ms) {
        assert(!selected);
        now += ms;
    }
    bool busy() const { return now < readyAt; }
    void select() {
        assert(!selected && !busy() && pinsWritten.back() == Bytes({5, 0xe0}));
        selected = true;
        frames.emplace_back();
    }
    uint8_t transfer(uint8_t byte) {
        assert(selected);
        auto& frame = frames.back();
        frame.push_back(byte);
        if (frame.front() == 0xc0 && frame.size() == 2) {
            const auto cmd = frames.at(frames.size() - 2).front();
            if (cmd == faultCommand) return faultStatus;
            return cmd == 0x82 ? 0x52 : 0x22;
        }
        if (frame.front() == 0x17) {
            if (frame.size() == 2) return 0x54;
            return frame.size() == 3 ? errors >> 8 : errors & 0xff;
        }
        if (frame.front() == 0x15) return frame.size() == 2 ? sampleStatus : 191;
        return 0x28; // A latched command error during writes must be ignored.
    }
    void release() {
        assert(selected);
        selected = false;
        readyAt = now + (frames.back().front() == stuckAfter ? 100 : 1);
    }
};

struct Receiver : LoRaReceiver<Bus> {
    bool setChannel(int) { assert(false); return false; }
    bool start(RadioMode mode) {
        assert(mode == RadioMode::LoRa && !active());
        return LoRaReceiver::start();
    }
    const char* loraError() const { return error(); }
};

static void receiverTests() {
    const std::vector<Bus::Bytes> writes = {
        {0x80, 0}, {0x96, 0}, {0x97, 6, 0, 1, 0x40}, {0x07, 0, 0}, {0x89, 0x7f},
        {0x9d, 1}, {0x8a, 1}, {0x98, 0xd7, 0xdb}, {0x86, 0x36, 0x40, 0, 0},
        {0x8b, 9, 4, 3, 0}, {0x82, 0xff, 0xff, 0xff}
    };
    Radios app;
    Receiver device;
    auto& bus = device.bus;
    bus.errors = 0xfe80; // Reserved bits are not device faults.
    assert(app.update(0, true, 0, device));
    assert(shows(app, "-96 dBm") && !bus.selected);
    assert(bus.pinsWritten == std::vector<Bus::Bytes>({{5, 0}, {3, 0xe0}, {7, 0},
                                                       {5, 0x80}, {5, 0xe0}}));
    assert(bus.frames.size() == 2 * writes.size() + 2);
    assert(bus.frames[2 * writes.size()] == Bus::Bytes({0x17, 0, 0, 0}));
    for (size_t i = 0; i < writes.size(); ++i) {
        assert(bus.frames[i * 2] == writes[i]);
        assert(bus.frames[i * 2 + 1] == Bus::Bytes({0xc0, 0}));
    }
    assert(bus.frames.back() == Bus::Bytes({0x15, 0, 0}));
    bus.sampleStatus = 0x24; // Left RX after the first sample.
    assert(app.update(250, true, -1, device));
    assert(!device.active() && shows(app, "RSSI failed") && !shows(app, "dBm"));

    auto failed = [&](const char* reason) {
        assert(app.update(500, true, 0, device));
        assert(app.mode() == RadioMode::Off && shows(app, reason) && !shows(app, "dBm"));
        assert(!bus.selected && !device.active());
        if (bus.online) assert(bus.pinsWritten.back() == Bus::Bytes({5, 0}));
        else assert(bus.pinsWritten.empty());
    };
    const char* stages[] = {"Standby fail", "LDO failed", "TCXO failed", "Clear failed",
                            "Calib failed", "Switch failed", "Mode failed", "Image failed",
                            "Freq failed", "Mod failed", "RX failed"};
    for (size_t i = 0; i < writes.size(); ++i) {
        bus = {};
        bus.faultCommand = writes[i][0];
        bus.faultStatus = i + 1 == writes.size() ? 0x24 : 0x28;
        failed(stages[i]);
        assert(bus.frames.size() == 2 * (i + 1));
    }
    for (uint8_t status : {0, 0xff, 0x26, 0x2a, 0x54}) {
        bus = {};
        bus.faultCommand = 0x80;
        bus.faultStatus = status;
        failed(status == 0 || status == 0xff ? "SPI no reply" : "Standby fail");
    }
    for (uint16_t errors : {0x10, 0x20, 0x40, 0x100}) {
        bus = {};
        bus.errors = errors;
        failed(errors == 0x10 ? "Calib failed" : errors == 0x20 ? "TCXO failed" :
               errors == 0x40 ? "PLL failed" : "RX fault");
        assert(bus.frames.back().front() == 0x17);
    }
    bus = {};
    bus.online = false;
    failed("SPI offline");
    for (int i = 1; i <= 5; ++i) {
        bus = {};
        bus.failPin = i;
        failed(i <= 3 ? "I2C setup" : i == 4 ? "I2C reset" : "I2C RX power");
        assert(bus.frames.empty());
    }
    bus = {};
    bus.stuckAfter = 0x80;
    failed("BUSY timeout");
    assert(bus.frames.size() == 1 && bus.now == 250);

    // Block a new start through partial startup and a failed power-down.
    bus = {};
    bus.failPin = 6;
    bus.faultCommand = 0x97;
    assert(app.update(600, true, 0, device));
    assert(app.stopping() && device.active() && shows(app, "Stop failed"));
    assert(app.update(601, false, 1, device));
    assert(!app.stopping() && !device.active() && bus.pinsWritten.back() == Bus::Bytes({5, 0}));
    assert(shows(app, "TCXO failed"));
    bus.faultCommand = 0;
    assert(app.update(602, true, 0, device) && shows(app, "-96 dBm"));
    assert(app.update(603, false, -1, device) && !device.active());
}

static void pulseCleanup() {
    for (int reason = 0; reason < 6; ++reason) {
        Radios app;
        Device device;
        assert(app.update(0, true, 0, device));
        for (int i = 1; i < 4; ++i) assert(app.update(i * 250, true, -1, device));
        device.dbm = -88;
        assert(app.update(1000, true, -1, device));
        assert(app.pulse().peakCount() == 1 && app.toneHz(1000));
        device.failRead = reason == 0;
        device.failStop = reason == 1;
        const int request = reason == 2 ? 1 : reason == 3 ? 0 : -1;
        const uint32_t now = reason == 4 ? Radios::limitMs : 1250;
        assert(app.update(now, reason != 1 && reason != 5, request, device));
        assert(app.stopping() == device.failStop);
        assert(!app.pulse().count() && !app.pulse().peakCount() && !app.pulse().alert());
        assert(!app.toneHz(now) && !app.toneHz(now + 1000));
        assert(!shows(app, "Listening") && !app.high());
        assert(app.historyCount() == 1 && !app.summary());
        if (device.failStop) {
            assert(app.update(now + 1, true, 2, device));
            device.failStop = false;
            assert(app.update(now + 2, true, 3, device));
            assert(app.historyCount() == 1 && !app.summary() && app.threshold() == -80);
        }
        if (reason == 2) assert(app.mode() == RadioMode::Ieee && shows(app, "Ch 15"));
    }
}

static void threshold() {
    Radios app;
    Device device;
    assert(app.threshold() == -80 && !app.high());
    for (int i = 0; i < 17; ++i) {
        assert(app.update(i, true, 2, device));
        assert(app.threshold() == -120 + (9 + i) % 17 * 5);
    }
    assert(!device.starts && !app.historyCount());
    device.dbm = -80;
    assert(app.update(50, true, 0, device) && app.high() && shows(app, "HIGH"));
    assert(app.update(100, true, 2, device) && !app.high() && !shows(app, "HIGH"));
    assert(app.threshold() == -75 && device.reads == 1);
    device.dbm = -70;
    assert(app.update(300, true, 2, device) && app.high() && device.reads == 2);
    assert(app.update(550, true, 3, device) && app.showPeaks() && device.reads == 3);
    assert(app.update(50 + Radios::limitMs, true, 2, device) && !app.showPeaks());
    assert(!app.high() && app.threshold() == -70 && !app.toneHz(50 + Radios::limitMs));
}

static void history() {
    Radios app;
    Device device;
    assert(app.update(0, true, 3, device) && !app.summary() && !device.starts);
    device.failStart = true;
    assert(app.update(1, true, 0, device) && !app.historyCount());
    device.failStart = false;
    device.failRead = true;
    assert(app.update(2, true, 0, device) && !app.historyCount());
    device.failRead = false;
    for (int i = 0; i < 8; ++i) {
        const uint32_t t = 1000 * (i + 1);
        device.dbm = -100 + i;
        assert(app.update(t, true, 0, device));
        device.dbm += 4;
        assert(app.update(t + 250, true, -1, device));
        assert(app.update(t + 260, false, -1, device));
        assert(!app.pulse().count() && !app.summary());
    }
    const int starts = device.starts;
    assert(app.historyCount() == Radios::historyCapacity);
    for (int i = 0; i < Radios::historyCapacity; ++i) {
        assert(app.update(9000 + i, true, 3, device));
        const auto* entry = app.summary();
        assert(entry && entry->count == 2 && entry->minimum == -93 - i);
        assert(entry->mean() == -91 - i && entry->maximum == -89 - i);
        assert(!app.toneHz(9000 + i) && device.starts == starts);
    }
    assert(app.update(9010, true, 3, device) && !app.summary());
    assert(app.update(9011, true, 3, device) && app.summary());
    assert(!app.update(9012, false, -1, device) && !app.summary());
    assert(app.update(9013, true, 1, device) && !app.high());
    assert(app.update(9014, true, 3, device) && app.summary());
    assert(app.update(9015, true, 1, device) && !app.summary());
    assert(app.update(9016, true, 3, device) && app.summary()->mean() == -91);
}

static void energy() {
    Radios app;
    Device device;
    const uint32_t first = UINT32_MAX - 1100;
    device.dbm = -80;
    assert(app.update(first, true, 1, device));
    assert(app.fresh() && device.channel == 15 && app.channel() == 15);
    assert(app.channelStats(15).count == 1 && shows(app, "Channel >"));
    for (int step = 1; step <= 16; ++step) {
        const int ch = 11 + (4 + step) % 16;
        const uint32_t now = first + step * Radios::sampleMs;
        assert(app.update(now - 1, true, 2, device));
        assert(app.channel() == ch && device.channel == ch && !app.fresh());
        assert(shows(app, "-- dBm") && !app.toneHz(now - 1));
        device.dbm = -100 + step;
        assert(app.update(now, true, -1, device));
        assert(app.fresh() && app.dbm() == device.dbm && !app.high());
        assert(app.channelStats(ch).minimum == device.dbm);
        assert(app.channelStats(ch).count == (step == 16 ? 2 : 1));
    }
    assert(device.reads == 17 && app.channelStats(15).mean() == -82);
    assert(app.channelStats(16).mean() == -99 && app.channelStats(14).maximum == -85);
    assert(app.threshold() == -80 && device.starts == 1);
    assert(app.update(first + Radios::limitMs, true, 2, device));
    assert(shows(app, "Timed out") && !app.fresh() && !app.historyCount());
    for (int ch = 11; ch <= 26; ++ch) assert(!app.channelStats(ch).count);

    device.failChannel = true;
    assert(app.update(60001, true, 1, device));
    assert(shows(app, "Channel error") && !shows(app, "dBm") && device.reads == 17);
    device.failChannel = false;
    assert(app.update(60002, true, 1, device));
    device.failChannel = device.failStop = true;
    assert(app.update(60252, true, 2, device));
    assert(app.stopping() && !app.fresh() && !app.channelStats(15).count);
    assert(app.update(60253, true, 0, device));
    assert(device.starts == 3 && device.reads == 18);
    device.failStop = device.failChannel = false;
    assert(app.update(60254, false, 0, device) && app.mode() == RadioMode::Off);
    assert(app.update(60255, true, 1, device) && device.channel == 15);
    assert(app.update(60505, true, 2, device) && device.channel == 16 && app.fresh());
    assert(app.update(60506, true, 0, device));
    assert(app.mode() == RadioMode::LoRa && !app.channelStats(16).count && !app.fresh());
}

int main() {
    energy();
    threshold();
    history();
    pulseCleanup();
    receiverTests();
    Radios app;
    Device device;
    assert(!app.update(0, true, -1, device));
    assert(!app.update(1, false, 0, device));
    assert(!device.starts && !device.reads && !device.stops);
    assert(shows(app, "LoRa needs antenna") && shows(app, "Radios off"));

    const uint32_t first = UINT32_MAX - 100;
    assert(app.update(first, true, 0, device));
    assert(device.mode == RadioMode::LoRa && shows(app, "Listening") && !shows(app, "LoRa needs antenna"));
    assert(shows(app, "-128 dBm") && shows(app, "Stop"));
    device.dbm = -52;
    assert(!app.update(first + Radios::sampleMs - 1, true, -1, device));
    assert(device.reads == 1 && app.dbm() == -128);
    assert(app.update(first + Radios::sampleMs, true, -1, device));
    assert(device.reads == 2 && shows(app, "-52 dBm"));
    assert(app.update(first + Radios::limitMs, true, 1, device));
    assert(shows(app, "Timed out") && device.starts == 1 && !shows(app, "dBm"));

    assert(app.update(60000, true, 1, device));
    assert(device.mode == RadioMode::Ieee && shows(app, "Ch 15"));
    assert(shows(app, "LoRa needs antenna"));
    assert(app.update(60001, true, 0, device));
    assert(device.mode == RadioMode::LoRa);
    device.failStop = true;
    assert(app.update(60002, true, 1, device));
    assert(app.stopping() && shows(app, "Stop failed") && !shows(app, "dBm"));
    assert(device.starts == 3 && device.mode == RadioMode::LoRa);
    device.failStop = false;
    assert(app.update(60003, false, 1, device));
    assert(!app.stopping() && device.mode == RadioMode::Off);

    for (int i = 0; i < 2; ++i) {
        device.failStart = true;
        assert(app.update(60100, true, i, device));
        assert(shows(app, i ? "Start failed" : "TCXO failed") && device.mode == RadioMode::Off);
        device.failStart = false;
        assert(app.update(60101, true, i, device));
        device.failRead = true;
        assert(app.update(60351, true, -1, device));
        assert(shows(app, i ? "Read failed" : "RSSI failed") && !shows(app, "dBm"));
        assert(device.mode == RadioMode::Off);
        device.failRead = false;
    }

    // Exercise explicit stops and hiding the tool (exit or blanking).
    for (int i = 0; i < 50; ++i) {
        assert(app.update(61000 + i, true, i % 2, device));
        assert(app.update(61000 + i, i % 4 < 2, i % 2, device));
        assert(app.mode() == RadioMode::Off && device.mode == RadioMode::Off);
    }
    assert(device.starts + 1 == device.stops); // One failed attempt.
}
