#pragma once

#include "Companion.h"
#ifdef ARDUINO
#include <Arduino_Nesso_N1.h>
#endif

namespace wolfy {

#ifdef ARDUINO
struct NessoBuzzer {
    bool attach(uint16_t hz) { return ledcAttach(BEEP_PIN, hz, 8); }
    bool tune(uint16_t hz) { return ledcChangeFrequency(BEEP_PIN, hz, 8) != 0; }
    bool write(uint8_t duty) { return ledcWrite(BEEP_PIN, duty); }
};
#endif

class Feedback {
public:
    bool quiet() const { return led_ == 0 && duty_ == 0; }
    bool soundOk() const { return soundOk_; }

    // Service even when asleep to retry a failed switch-off. NessoDisplay
    // configures the active-low LED on bit 7 of the second PI4IOE5V6408.
    template<class Regs, class Buzzer>
    void update(Regs& regs, const Companion& companion, Buzzer& buzzer,
                uint8_t volume, uint16_t toolHz) {
        const uint16_t hz = companion.beep() ? 1800 : toolHz;
        soundOk_ = sound(buzzer, companion.sound() ? hz : 0, volume);

        const bool light = companion.light();
        if (light == led_) return;
        constexpr uint8_t mask = 1u << 7;
        uint8_t port;
        if (!regs.read(0x44, 0x05, &port, 1)) return;
        port = light ? port & ~mask : port | mask;
        // A failed write may have reached the device. Retry even if the
        // next requested state matches the last acknowledged state.
        led_ = regs.write(0x44, 0x05, &port, 1) ? light : -1;
    }

private:
    template<class Buzzer>
    bool sound(Buzzer& buzzer, uint16_t hz, uint8_t volume) {
        if (!hz || !volume) {
            if (duty_ != 0) duty_ = buzzer.write(0) ? 0 : -1;
            return duty_ == 0;
        }

        const int duty = volume == 1 ? 12 : volume == 2 ? 40 : 128;
        if (hz == frequency_ && duty == duty_) return true;
        if (!frequency_) {
            if (!buzzer.attach(hz)) return false;
        } else if (hz != frequency_ && !buzzer.tune(hz)) {
            duty_ = buzzer.write(0) ? 0 : -1;
            return false;
        }
        frequency_ = hz;
        duty_ = buzzer.write(duty) ? duty : -1;
        return duty_ == duty;
    }

    int led_ = -1;
    uint16_t frequency_ = 0;
    int duty_ = 0;
    bool soundOk_ = true;
};

} // namespace wolfy
