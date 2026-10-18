#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "BatteryI2c.h"

/// Battery board on J2 (its J9): an I2C slave at 0x2E that reports charge, voltage,
/// temperature and faults (register map: lib/BatteryI2c/battery_i2c.h).
///
/// J2 joins the sensor I2C bus through two pass FETs (Q2, Q3) that conduct only while
/// GPIO21 is high. The battery board's pull-ups sit on a rail that is off whenever its
/// output is off, and would then drag SDA/SCL down to about half the supply. So the link
/// is closed only while the battery board answers, and opened again the moment it stops
/// or a sensor on the shared bus fails.

/// Opens the link (GPIO21 low). Call first in setup(), before any I2C traffic.
void battery_link_begin(TwoWire &wire);

/// Call about once a second, after reading the sensors. `sensorBusOk` is false when a
/// fitted sensor did not answer on this pass.
void battery_link_poll(bool sensorBusOk);

/// True while the battery board is answering.
bool battery_link_connected();

/// Last state read from the battery board; meaningful while connected.
const BatteryState &battery_link_state();

/// 0-100, or -1 when the board is not connected or has no valid reading.
int battery_link_percent();
