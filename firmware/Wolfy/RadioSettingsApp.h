#pragma once

#include <cstdio>
#include <cstring>
#include "AppSDK.h"
#include "RadioPolicy.h"
#include "ToolboxView.h"

namespace wolfy {

class RadioSettingsApp {
    static constexpr Rect controls[]{
        {4, 66, 75, 30}, {83, 66, 74, 30}, {161, 66, 75, 30},
        {4, 100, 113, 31}, {123, 100, 113, 31}
    };

public:
    static constexpr AppDescriptor descriptor{"Radio Settings", controls};

    template<class Devices>
    bool update(uint32_t, int pressed, Devices& devices, const char* radioStatus) {
        auto& radio = devices.radioSetup;
        auto state = radio.state();
        if (pressed >= 0 && !std::strcmp(radioStatus, "Off") && state.available) {
            auto config = state.config;
            switch (pressed) {
            case 0: config.france = !config.france; radio.configure(config); break;
            case 1:
                config.spreadingFactor = config.spreadingFactor == 9 ? 7 : config.spreadingFactor + 1;
                radio.configure(config);
                break;
            case 2: config.slowFsk = !config.slowFsk; radio.configure(config); break;
            case 3: radio.confirmAntenna(); break;
            case 4: radio.toggleTransmit(); break;
            }
            state = radio.state();
        }
        const bool changed = used_ != state.used;
        config_ = state.config;
        used_ = state.used;
        antenna_ = state.antenna;
        tx_ = state.tx;
        available_ = state.available;
        return pressed >= 0 || changed;
    }

    template<class Devices>
    void leave(Devices&) {}

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        char airtime[32], lora[16], fsk[16];
        std::snprintf(airtime, sizeof airtime, "TX left %lu / 36000 ms", static_cast<unsigned long>(RadioAirtime::limit - used_));
        std::snprintf(lora, sizeof lora, "LoRa SF%u", unsigned(config_.spreadingFactor));
        std::snprintf(fsk, sizeof fsk, "FSK %d k", config_.bitRate());
        ui::label(c, {4, 34, 232, 15}, available_ ? airtime : "Radio storage error", 1, ui::amber);
        ui::label(c, {4, 49, 232, 15}, "Private link 868.3 MHz  0 dBm", 1, ui::muted);
        const char* labels[]{config_.france ? "France" : "Region Off", lora, fsk,
                             antenna_ ? "Antenna OK" : "Confirm ant", tx_ ? "TX enabled" : "Enable TX"};
        const bool enabled[]{true, true, true, bool(config_.france), antenna_};
        for (int i = 0; i < descriptor.count; ++i) {
            ui::tile(c, controls[i], i == focus);
            ui::label(c, controls[i], labels[i], i < 3 ? 1 : 1.5f,
                      enabled[i] && available_ ? ui::white : ui::muted);
        }
    }

private:
    RadioConfig config_;
    uint32_t used_ = 0;
    bool antenna_ = false, tx_ = false, available_ = false;
};

} // namespace wolfy
