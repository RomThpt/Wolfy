#pragma once

#include <stdint.h>
#include <stdio.h>

namespace wolfy {

struct BatteryDisplay {
  char percent[5] = "-";
  char voltage[8] = "-";
  const char* status = "-";
};

class Battery {
 public:
  const BatteryDisplay& display() const { return display_; }
  int percent() const { return percent_; }
  bool charging() const { return charging_; }

  // read(address, register, bytes, count) must return true only for a complete
  // transfer. Force a fresh sample when opening the tool.
  template <typename Registers>
  bool update(uint32_t nowMs, Registers& regs, bool force = false) {
    if (!force && sampled_ && nowMs - lastMs_ < 1000) {
      return false;
    }
    lastMs_ = nowMs;
    sampled_ = true;
    display_ = {};
    percent_ = -1;
    charging_ = false;

    uint16_t remaining, full;
    if (readGauge(regs, kRemaining, remaining) && readGauge(regs, kFull, full) &&
        full != 0 && remaining <= full) {
      percent_ = (100UL * remaining + full / 2) / full;
      snprintf(display_.percent, sizeof(display_.percent), "%u%%", unsigned(percent_));
    }

    uint16_t millivolts;
    if (readGauge(regs, kVoltage, millivolts)) {
      const unsigned hundredths = (millivolts + 5U) / 10;
      snprintf(display_.voltage, sizeof(display_.voltage), "%u.%02u V",
               hundredths / 100, hundredths % 100);
    }

    uint8_t status;
    if (regs.read(kCharger, kSystemStatus, &status, 1)) {
      static constexpr const char* states[] = {
          "Not charging", "Pre-charge", "Charging", "Full"};
      const int state = (status >> 3) & 3;
      display_.status = states[state];
      charging_ = state == 1 || state == 2;
    }
    return true;
  }

 private:
  // Arduino_Nesso_N1: BQ27220 gauge words and AW32001 charger status byte.
  static constexpr uint8_t kGauge = 0x55;
  static constexpr uint8_t kVoltage = 0x08;
  static constexpr uint8_t kRemaining = 0x10;
  static constexpr uint8_t kFull = 0x12;
  static constexpr uint8_t kCharger = 0x49;
  static constexpr uint8_t kSystemStatus = 0x08;

  template <typename Registers>
  static bool readGauge(Registers& regs, uint8_t reg, uint16_t& word) {
    uint8_t bytes[2];
    if (!regs.read(kGauge, reg, bytes, sizeof(bytes))) {
      return false;
    }
    word = bytes[0] | (uint16_t(bytes[1]) << 8);
    return true;
  }

  BatteryDisplay display_;
  int percent_ = -1;
  bool charging_ = false;
  uint32_t lastMs_ = 0;
  bool sampled_ = false;
};

}  // namespace wolfy
