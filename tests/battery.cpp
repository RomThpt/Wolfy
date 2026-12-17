#include "Battery.h"

#include <cassert>
#include <cstdlib>
#include <cstring>

namespace {

struct FakeRegisters {
  uint16_t remaining = 125;
  uint16_t full = 250;
  uint16_t millivolts = 3995;
  uint8_t status = 0;
  uint8_t failedGaugeReg = 0;
  bool chargerFailed = false;
  unsigned reads = 0;

  bool read(uint8_t address, uint8_t reg, uint8_t* bytes, size_t count) {
    ++reads;
    if (address == 0x49) {
      assert(reg == 0x08 && count == 1);
      bytes[0] = status;
      return !chargerFailed;
    }

    assert(address == 0x55 && count == 2);
    uint16_t value;
    switch (reg) {
      case 0x08: value = millivolts; break;
      case 0x10: value = remaining; break;
      case 0x12: value = full; break;
      default: assert(false); return false;
    }
    bytes[0] = value & 0xff;
    if (reg == failedGaugeReg) {
      return false;  // Short transfer, only the low byte arrived.
    }
    bytes[1] = value >> 8;
    return true;
  }
};

void expect(const wolfy::Battery& battery, const char* percent,
            const char* voltage, const char* status) {
  const auto& display = battery.display();
  assert(std::strcmp(display.percent, percent) == 0);
  assert(battery.percent() == (*percent == '-' ? -1 : std::atoi(percent)));
  assert(battery.charging() == (std::strcmp(status, "Charging") == 0 ||
                               std::strcmp(status, "Pre-charge") == 0));
  assert(std::strcmp(display.voltage, voltage) == 0);
  assert(std::strcmp(display.status, status) == 0);
}

void testRefreshAndCharger() {
  wolfy::Battery battery;
  FakeRegisters regs;
  expect(battery, "-", "-", "-");
  assert(battery.update(0, regs));
  expect(battery, "50%", "4.00 V", "Not charging");
  regs.status = 0xe7;  // Every bit outside the charge field is set.
  assert(!battery.update(999, regs));
  assert(regs.reads == 4);
  assert(battery.update(1000, regs));
  expect(battery, "50%", "4.00 V", "Not charging");
  regs.status = 0x08;
  assert(battery.update(2000, regs));
  expect(battery, "50%", "4.00 V", "Pre-charge");
  regs.status = 0x10;
  assert(battery.update(3000, regs));
  expect(battery, "50%", "4.00 V", "Charging");
  regs.status = 0x18;
  assert(battery.update(3001, regs, true));
  expect(battery, "50%", "4.00 V", "Full");

  assert(battery.update(UINT32_MAX - 499, regs));
  assert(!battery.update(499, regs));
  assert(battery.update(500, regs));
}

void testFailedReadsAndRecovery() {
  wolfy::Battery battery;
  FakeRegisters regs;
  regs.remaining = 0;
  regs.status = 0x10;
  battery.update(0, regs);
  expect(battery, "0%", "4.00 V", "Charging");
  regs.failedGaugeReg = 0x10;
  battery.update(1000, regs);
  expect(battery, "-", "4.00 V", "Charging");
  regs.failedGaugeReg = 0x12;
  battery.update(2000, regs);
  expect(battery, "-", "4.00 V", "Charging");
  regs.failedGaugeReg = 0x08;
  battery.update(3000, regs);
  expect(battery, "0%", "-", "Charging");
  regs.failedGaugeReg = 0;
  regs.chargerFailed = true;
  battery.update(4000, regs);
  expect(battery, "0%", "4.00 V", "-");
  regs.full = 0;
  regs.failedGaugeReg = 0x08;
  battery.update(5000, regs);
  expect(battery, "-", "-", "-");
  regs = FakeRegisters{};
  battery.update(6000, regs);
  expect(battery, "50%", "4.00 V", "Not charging");
}

void testCapacityAndRounding() {
  wolfy::Battery battery;
  FakeRegisters regs;
  regs.full = 0;
  battery.update(0, regs);
  expect(battery, "-", "4.00 V", "Not charging");
  regs.full = 124;
  battery.update(1000, regs);
  expect(battery, "-", "4.00 V", "Not charging");
  regs.full = 1000;
  regs.millivolts = 3784;
  battery.update(2000, regs);
  expect(battery, "13%", "3.78 V", "Not charging");
  regs.remaining = regs.full = UINT16_MAX;
  regs.millivolts = 3785;
  battery.update(3000, regs);
  expect(battery, "100%", "3.79 V", "Not charging");
}

}  // namespace

int main() {
  testRefreshAndCharger();
  testFailedReadsAndRecovery();
  testCapacityAndRounding();
}
