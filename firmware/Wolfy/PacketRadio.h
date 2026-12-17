#pragma once

#include <Arduino_Nesso_N1.h>
#include <RadioLib.h>
#include "Board.h"

namespace wolfy {

// Nesso N1 SX1262. Use the SPI instance already owned by the display.
// Reset is on the expander, never a GPIO. DIO2 handles RX/TX switching.
class PacketRadio {
    Module module_{LORA_CS, LORA_IRQ, RADIOLIB_NC, LORA_BUSY, SPI,
                   SPISettings(2000000, MSBFIRST, SPI_MODE0)};
    bool powered_ = false;

    static bool pins(uint8_t reg, uint8_t bits) {
        Registers<TwoWire> io(Wire);
        uint8_t value;
        if (!io.read(0x43, reg, &value, 1)) return false;
        value = (value & 0x1f) | bits;
        return io.write(0x43, reg, &value, 1);
    }

public:
    SX1262 radio{&module_};

    // A partial start also requires stop(). Call the modem-specific begin
    // with its config struct between prepare() and ready().
    bool prepare() {
        if (powered_ || !SPI.bus()) return false;
        powered_ = true;
        if (!pins(0x05, 0) || !pins(0x03, 0xe0) || !pins(0x07, 0)) return false;
        delay(100);
        if (!pins(0x05, 0x80)) return false;
        delay(100);
        if (!pins(0x05, 0xe0)) return false; // Keep switch and LNA powered.
        pinMode(LORA_BUSY, INPUT);
        module_.spiConfig.timeout = 50;
        radio.resetOnStartup = false;
        radio.tcxoVoltage = 3.0f;
        radio.useRegulatorLDO = true;
        return !digitalRead(LORA_BUSY);
    }

    bool ready() {
        return powered_ && radio.tcxoVoltage == 3.0f &&
               radio.setDio2AsRfSwitch(true) == RADIOLIB_ERR_NONE;
    }

    bool stop() {
        if (powered_ && !pins(0x05, 0)) return false;
        powered_ = false;
        return true;
    }
};

} // namespace wolfy
