#pragma once

#include <cstdio>
#include "AppSDK.h"
#include "ToolboxView.h"

namespace wolfy {

class SensorsApp {
    // ADD0 to GND, SDA or SCL. The onboard charger already occupies 0x49.
    static constexpr uint8_t addresses[]{0x48, 0x4A, 0x4B};

public:
    static constexpr AppDescriptor descriptor{"Sensors", layout::themes};

    bool active() const { return running_; }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char*) {
        if (pressed == 1 || pressed == 2) {
            running_ = false;
            if (pressed == 2) index_ = (index_ + 1) % 3;
            sensor_ = "TMP116 / TMP117";
            status_ = "Ready";
            return true;
        }
        if (pressed == 0) running_ = true;
        if (!running_ || (pressed != 0 && now - last_ < 1100)) return false;
        last_ = now;
        auto read = [&](uint8_t reg, int& word) {
            uint8_t bytes[2];
            if (!devices.ports.read(addresses[index_], reg, bytes, 2)) return false;
            word = (int(bytes[0]) << 8) | bytes[1];
            return true;
        };

        // Confirm the device on every refresh before reading other registers.
        int id, config, raw;
        sensor_ = "Qwiic";
        if (!read(0x0F, id)) return fail("ID error");
        const bool tmp117 = (id & 0x0FFF) == 0x0117; // Upper nibble is a revision.
        if (!tmp117 && id != 0x1116) return fail("Unknown ID");
        sensor_ = tmp117 ? "TMP117" : "TMP116";
        if (!read(0x01, config)) return fail("Read error");
        if (!(config & 0x2000)) {
            status_ = "Waiting";
            return true;
        }
        if (!read(0x00, raw)) return fail("Read error");
        if (raw >= 0x8000) raw -= 65536;
        if (raw < -55 * 128 || raw > (tmp117 ? 150 : 125) * 128) return fail("Range error");
        std::snprintf(value_, sizeof value_, "%.2f C", raw / 128.0);
        status_ = nullptr;
        return true;
    }

    template<class Devices>
    void leave(Devices&) { *this = {}; }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        const char* labels[]{"Read", "Stop", "Addr"};
        for (int i = 0; i < 3; ++i) {
            ui::tile(c, layout::themes[i], i == focus);
            ui::label(c, layout::themes[i], labels[i], 1.5f);
        }
        char address[16];
        std::snprintf(address, sizeof address, "Qwiic 0x%02X", unsigned(addresses[index_]));
        ui::label(c, {4, 35, 162, 20}, address, 1.5f, ui::muted);
        ui::label(c, {4, 55, 162, 24}, sensor_, 1.5f);
        ui::label(c, {4, 79, 162, 28}, status_ ? status_ : value_, 2, ui::amber);
        ui::label(c, {4, 107, 162, 24}, running_ ? "Polling" : "Off", 1.5f, ui::muted);
    }

private:
    bool fail(const char* reason) {
        running_ = false;
        status_ = reason;
        return true;
    }

    int index_ = 0;
    uint32_t last_ = 0;
    const char* sensor_ = "TMP116 / TMP117";
    const char* status_ = "Ready";
    char value_[16]{};
    bool running_ = false;
};

} // namespace wolfy
