#pragma once

#include <cstdio>
#include <cstdint>
#include <optional>

namespace wolfy {

// BQ27220 Current() is a signed little-endian word in mA. Avoid the
// battery helper's charger setup and reject incomplete transfers.
template<class Regs>
std::optional<int> currentMilliamps(Regs& regs) {
    uint8_t bytes[2];
    if (!regs.read(0x55, 0x0C, bytes, sizeof(bytes))) return {};
    const int word = bytes[0] | (int(bytes[1]) << 8);
    return word >= 0x8000 ? word - 65536 : word;
}

class Ports {
public:
    const char* qwiic() const { return scan_; }
    const char* grove() const { return gpio_; }
    const char* hat() const { return adc_; }
    const char* current() const { return current_; }
    const char* usb() const { return !streaming_ ? "Off" : sent_ ? "On" : "Wait"; }

    void exit() { *this = Ports{}; }

    // Control index in layout::remote order, or -1 between completed actions.
    template<class Device>
    bool update(uint32_t now, int control, Device& device) {
        if (control == 0) {
            next_ = 0x08;
            count_ = 0;
            std::snprintf(scan_, sizeof(scan_), "Scanning");
        }
        if (control == 3) streaming_ = !streaming_;
        const bool due = streaming_ && (control == 3 || now - last_ >= 1000);
        if (due || control == 1) {
            const auto bits = device.grove();
            if (bits) std::snprintf(gpio_, sizeof(gpio_), "IO0 %d  IO1 %d",
                                    *bits & 1, (*bits >> 1) & 1);
            else std::snprintf(gpio_, sizeof(gpio_), "Read error");
        }
        if (due || control == 2) {
            const auto pair = device.hat();
            char d2[8], d3[8];
            format(d2, pair.d2);
            format(d3, pair.d3);
            std::snprintf(adc_, sizeof(adc_), "%s / %s", d2, d3);
        }
        if (due || (control >= 0 && control < 3)) {
            format(current_, currentMilliamps(device));
        }
        if (due) {
            last_ = now;
            char line[80];
            const int n = std::snprintf(line, sizeof(line), "Grove %s, HAT D2/D3 %s, %s mA\n",
                                        gpio_, adc_, current_);
            sent_ = n > 0 && n < int(sizeof(line)) && device.send(line, n);
        }
        const bool finished = next_ && advance(device);
        return finished || due || (control >= 0 && control < 4);
    }

private:
    static void format(char (&out)[8], std::optional<int> value) {
        if (value) std::snprintf(out, sizeof(out), "%d", *value);
        else std::snprintf(out, sizeof(out), "-");
    }

    static bool internal(uint8_t address) {
        // FT6336, two expanders, charger, gauge and both BMI270 addresses.
        return address == 0x38 || address == 0x43 || address == 0x44 ||
               address == 0x49 || address == 0x55 || address == 0x68 || address == 0x69;
    }

    template<class Device>
    bool advance(Device& device) {
        // At most one address-only transaction between input polls.
        const uint8_t address = next_++;
        const auto result = device.probe(address);
        if (result == 0) {
            if (count_++ == 0) first_ = address;
        } else if (result != 2) { // Only an address NACK means absent.
            next_ = 0;
            std::snprintf(scan_, sizeof(scan_), "Bus error");
            return true;
        }
        while (internal(next_)) ++next_;
        if (next_ <= 0x77) return false;
        next_ = 0;
        if (!count_) std::snprintf(scan_, sizeof(scan_), "None found");
        else if (count_ == 1) std::snprintf(scan_, sizeof(scan_), "0x%02X", unsigned(first_));
        else std::snprintf(scan_, sizeof(scan_), "0x%02X +%d more", unsigned(first_), count_ - 1);
        return true;
    }

    char scan_[18] = "Scan";
    char gpio_[16] = "Read pins";
    char adc_[18] = "Read D2 / D3";
    char current_[8] = "-";
    uint8_t next_ = 0, first_ = 0, count_ = 0;
    uint32_t last_ = 0;
    bool streaming_ = false, sent_ = false;
};

} // namespace wolfy
