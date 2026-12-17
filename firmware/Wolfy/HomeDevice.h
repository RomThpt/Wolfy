#pragma once

#include <Arduino.h>
#include "HomeSerial.h"

namespace wolfy {

class HomeDevice {
public:
    bool start(int command, const HomeReading& last) {
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
        Serial.begin(115200);
        Serial.setTxTimeoutMs(0);
        for (int n = Serial.available(); n > 0; --n) Serial.read();
        return serial_.start(Serial, command, last);
#else
        return false;
#endif
    }
    HomeResult poll(HomeReading& reading) { return serial_.poll(Serial, reading); }
    void cancel() { serial_.cancel(); }

private:
    HomeSerial serial_;
};

} // namespace wolfy
