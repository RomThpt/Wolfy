#pragma once

#include <Arduino.h>
#include "ConfigSerial.h"

namespace wolfy {

template<class Nav>
class ConfigDevice {
public:
    explicit ConfigDevice(Nav& nav) : nav_(nav) {}

    bool start() {
        cancel();
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
        Serial.begin(115200);
        Serial.setTxTimeoutMs(0);
        for (int n = Serial.available(); n > 0; --n) Serial.read();
        return true;
#else
        return false;
#endif
    }

    ConfigState poll() {
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
        return serial_.poll(Serial, nav_);
#else
        return ConfigState::Failed;
#endif
    }

    bool apply() { return serial_.apply(nav_); }
    void cancel() { serial_ = {}; }

private:
    Nav& nav_;
    ConfigSerial serial_;
};

} // namespace wolfy
