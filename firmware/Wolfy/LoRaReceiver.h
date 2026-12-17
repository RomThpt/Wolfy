#pragma once

#include <initializer_list>
#include <stdint.h>

namespace wolfy {

// SX1262 on the Nesso N1. Measure instantaneous RSSI without reading packets.
template<class Bus>
class LoRaReceiver {
public:
    Bus bus;

    bool active() const { return active_; }
    const char* error() const { return error_; }

    bool start() {
        error_ = "";
        if (!bus.prepare()) return fail("SPI offline");
        active_ = true; // Even partial setup requires shutdown.

        // PI4IOE5V6408 P7 reset, P5 LNA, P6 antenna switch. Preload low
        // before enabling the outputs. Follow M5Stack's Nesso RX example.
        if (!bus.pins(0x05, 0) || !bus.pins(0x03, 0xe0) || !bus.pins(0x07, 0))
            return fail("I2C setup");
        bus.waitMs(100);
        if (!bus.pins(0x05, 0x80)) return fail("I2C reset");
        bus.waitMs(100);
        if (!bus.pins(0x05, 0xe0)) return fail("I2C RX power");

        // Frequency word = 868 MHz * 2^25 / 32 MHz. No transmit commands.
        const bool started =
            command({0x80, 0}, "Standby fail") &&
            command({0x96, 0}, "LDO failed") &&
            command({0x97, 6, 0, 1, 0x40}, "TCXO failed") && // DIO3, 3.0 V, 5 ms
            // Clear expected cold-start XOSC_START_ERR (SX1261/2 §13.3.6).
            command({0x07, 0, 0}, "Clear failed") &&
            command({0x89, 0x7f}, "Calib failed") &&
            command({0x9d, 1}, "Switch failed") && // DIO2 controls RF switch
            command({0x8a, 1}, "Mode failed") &&
            command({0x98, 0xd7, 0xdb}, "Image failed") &&
            command({0x86, 0x36, 0x40, 0, 0}, "Freq failed") &&
            command({0x8b, 9, 4, 3, 0}, "Mod failed") && // SF9, 125 kHz, 4/7
            command({0x82, 0xff, 0xff, 0xff}, "RX failed", rx) &&
            checkReceiver();
        if (started) bus.waitMs(10); // Let RSSI settle before the first sample.
        return started;
    }

    bool read(int& dbm) {
        if (!ready()) return false;
        bus.select();
        bus.transfer(0x15); // GetRssiInst
        const auto status = bus.transfer(0);
        const auto sample = bus.transfer(0);
        bus.release();
        if (!check(status, rx, "RSSI failed")) return false;
        dbm = -(sample + 1) / 2;
        return true;
    }

    bool stop() {
        if (active_ && !bus.pins(0x05, 0)) return false;
        active_ = false;
        return true;
    }

private:
    static constexpr uint8_t standby = 0x20, rx = 0x50;

    bool fail(const char* reason) {
        error_ = reason;
        return false;
    }

    bool ready() {
        for (int i = 0; bus.busy(); ++i) {
            if (i == 50) return fail("BUSY timeout");
            bus.waitMs(1);
        }
        return true;
    }

    bool check(uint8_t status, uint8_t mode, const char* stage) {
        if (!status || status == 0xff) return fail("SPI no reply");
        // Bits 6:4 are chip mode. Command codes 3..5 indicate failure,
        // 6 is TX done and 7 reserved. Neither belongs in a receive session.
        if ((status & 0x70) != mode || ((status >> 1) & 7) >= 3) return fail(stage);
        return true;
    }

    // Check errors latched across calibration and RX startup, even when
    // the individual commands succeeded (SX1261/2 §13.6).
    bool checkReceiver() {
        if (!ready()) return false;
        bus.select();
        bus.transfer(0x17); // GetDeviceErrors
        const auto status = bus.transfer(0);
        const auto high = bus.transfer(0);
        const auto low = bus.transfer(0);
        bus.release();
        if (!check(status, rx, "RX check")) return false;
        if (low & 0x20) return fail("TCXO failed");
        if (low & 0x40) return fail("PLL failed");
        if (low & 0x1f) return fail("Calib failed");
        if (high & 1) return fail("RX fault"); // Bit 8. Ignore reserved bits.
        return true;
    }

    bool command(std::initializer_list<uint8_t> bytes, const char* stage, uint8_t mode = standby) {
        if (!ready()) return false;
        bus.select();
        for (auto byte : bytes) bus.transfer(byte);
        bus.release();

        // The write only completes after NSS rises and BUSY clears.
        // Status clocked out during that write can describe an older command.
        if (!ready()) return false;
        bus.select();
        bus.transfer(0xc0); // GetStatus
        const auto status = bus.transfer(0);
        bus.release();
        return check(status, mode, stage);
    }

    const char* error_ = "";
    bool active_ = false;
};

} // namespace wolfy
