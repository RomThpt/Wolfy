#pragma once

#include "Companion.h"
#ifdef ARDUINO
#include <Arduino_Nesso_N1.h>
#endif

namespace wolfy {

class Feedback {
public:
    bool quiet() const { return led_ == 0 && beeping_ == 0; }

    // Service even when asleep to retry a failed switch-off. NessoDisplay
    // configures the active-low LED on bit 7 of the second PI4IOE5V6408.
    template<class Regs, class Buzzer>
    void update(Regs& regs, const Companion& companion, Buzzer& buzzer) {
        const bool beep = companion.beep();
        if (beep != beeping_) beeping_ = buzzer.set(beep) ? beep : -1;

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

#ifdef ARDUINO
    template<class Regs>
    void update(Regs& regs, const Companion& companion, uint8_t volume) {
        buzzer_.duty = volume == 1 ? 12 : volume == 2 ? 40 : 128;
        update(regs, companion, buzzer_);
    }
#endif

private:
#ifdef ARDUINO
    struct Buzzer {
        bool set(bool enabled) {
            if (!attached && !enabled) return true;
            if (!attached) attached = ledcAttach(BEEP_PIN, 1800, 8);
            return attached && ledcWrite(BEEP_PIN, enabled ? duty : 0);
        }
        uint8_t duty = 128;
        bool attached = false;
    } buzzer_;
#endif
    int led_ = -1;
    int beeping_ = 0;
};

} // namespace wolfy
