#pragma once

#include <Arduino_Nesso_N1.h>
#include <esp32-hal-rmt.h>
#include "IrProfiles.h"

namespace wolfy {

class IrDevice {
public:
    bool send(IrFrame frame) {
        if (!frame.valid() || fault_) return false;
        for (size_t i = 0; i < frame.size(); ++i) {
            symbols_[i].level0 = 1;
            symbols_[i].duration0 = frame[i].mark;
            symbols_[i].level1 = 0;
            symbols_[i].duration1 = frame[i].space;
        }

        constexpr int pin = IR_TX_PIN;
        if (!rmtInit(pin, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 1000000)) return false;
        // The Arduino carrier polarity argument maps to polarity_active_low.
        const bool sent = rmtSetEOT(pin, LOW) &&
                          rmtSetCarrier(pin, true, false, 38000, 0.33f) &&
                          rmtWrite(pin, symbols_, frame.size(), 350);
        fault_ = !rmtDeinit(pin);
        if (!fault_) {
            pinMode(pin, OUTPUT);
            digitalWrite(pin, LOW);
        }
        return sent && !fault_;
    }

private:
    // Retain the buffer if a timed-out transfer fails to release its channel.
    rmt_data_t symbols_[IrFrame::capacity]{};
    bool fault_ = false;
};

} // namespace wolfy
