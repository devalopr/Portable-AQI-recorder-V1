#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "battery_i2c.h"
/* Arduino reader for the 18650 USB-C power board (see battery_i2c.h).
 * Connect SDA/SCL to J9 pins 1/2 and share ground; the battery board has
 * the pull-ups. Call Wire.begin(sda, scl) first; the bus may be shared with
 * other 3.3 V devices. Settings stay until the cell is removed, then go
 * back to 0.5 A / 100 %; the board's button can also change the rate. Read
 * them back and rewrite when they differ. */
struct BatteryState {
  uint8_t status, fault;
  int percent;        // 0-100, -1 = no valid reading
  int temperatureC;   // INT16_MIN = no reading
  uint16_t batteryMv, usbMv;
  uint8_t source;     // 0 unknown, 1 BC1.2, 2 Type-C 1.5 A, 3 Type-C 3 A
  uint16_t chargeMa;  // nominal, 0 = not charging
  uint8_t chargeLimit, chargeRate, control;
  bool usbPresent() const { return status & BATTERY_STATUS_USB_PRESENT; }
  bool charging() const { return status & BATTERY_STATUS_CHARGING; }
  bool full() const { return status & (BATTERY_STATUS_FULL | BATTERY_STATUS_AT_LIMIT); }
};
class BatteryI2c {
 public:
  explicit BatteryI2c(TwoWire &wire = Wire, uint8_t address = BATTERY_I2C_ADDRESS)
      : wire_(wire), address_(address) {}
  /* True when a board with the expected ID and protocol version answers. */
  bool probe() {
    uint8_t id[2];
    return readBytes(BATTERY_REG_ID, id, 2) && id[0] == BATTERY_I2C_ID && id[1] == BATTERY_I2C_VERSION;
  }
  bool read(BatteryState &s) {
    uint8_t b[BATTERY_REG_COUNT];
    if (!readBytes(0, b, sizeof b) || b[BATTERY_REG_ID] != BATTERY_I2C_ID) return false;
    s.status = b[BATTERY_REG_STATUS];
    s.fault = b[BATTERY_REG_FAULT];
    s.percent = b[BATTERY_REG_PERCENT] == BATTERY_PERCENT_UNKNOWN ? -1 : b[BATTERY_REG_PERCENT];
    int8_t t = (int8_t)b[BATTERY_REG_TEMPERATURE];
    s.temperatureC = t == BATTERY_TEMPERATURE_UNKNOWN ? INT16_MIN : t;
    s.batteryMv = (uint16_t)(b[BATTERY_REG_BATTERY_MV] | b[BATTERY_REG_BATTERY_MV + 1] << 8);
    s.usbMv = (uint16_t)(b[BATTERY_REG_USB_MV] | b[BATTERY_REG_USB_MV + 1] << 8);
    s.source = b[BATTERY_REG_SOURCE];
    s.chargeMa = (uint16_t)(b[BATTERY_REG_CHARGE_10MA] * 10u);
    s.chargeLimit = b[BATTERY_REG_CHARGE_LIMIT];
    s.chargeRate = b[BATTERY_REG_CHARGE_RATE];
    s.control = b[BATTERY_REG_CONTROL];
    return true;
  }
  /* 50-90, or 100 for a full charge. The board clamps: below 50 becomes 50, 91-99 become 100. */
  bool setChargeLimit(uint8_t percent) { return writeByte(BATTERY_REG_CHARGE_LIMIT, percent); }
  /* 0 = 0.45 A, 1 = 0.95 A, 2 = 1.45 A nominal cell current. */
  bool setChargeRate(uint8_t rate) { return rate <= 2 && writeByte(BATTERY_REG_CHARGE_RATE, rate); }
  bool setControl(bool storage, bool inhibitCharging) {
    return writeByte(BATTERY_REG_CONTROL, (uint8_t)((storage ? BATTERY_CONTROL_STORAGE : 0) |
                                                    (inhibitCharging ? BATTERY_CONTROL_INHIBIT : 0)));
  }
  bool clearFaults() { return writeByte(BATTERY_REG_COMMAND, BATTERY_COMMAND_CLEAR_FAULTS); }

 private:
  bool readBytes(uint8_t reg, uint8_t *out, size_t n) {
    wire_.beginTransmission(address_);
    wire_.write(reg);
    if (wire_.endTransmission(false) != 0) return false;
    if (wire_.requestFrom(address_, (uint8_t)n) != n) return false;
    for (size_t i = 0; i < n; ++i) out[i] = (uint8_t)wire_.read();
    return true;
  }
  bool writeByte(uint8_t reg, uint8_t value) {
    wire_.beginTransmission(address_);
    wire_.write(reg);
    wire_.write(value);
    return wire_.endTransmission() == 0;
  }
  TwoWire &wire_;
  uint8_t address_;
};
