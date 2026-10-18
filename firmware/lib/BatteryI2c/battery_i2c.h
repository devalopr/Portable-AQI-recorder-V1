#ifndef BATTERY_I2C_H
#define BATTERY_I2C_H
/* Host interface of the 18650 USB-C power board, revision 1. Shared by the
 * CH32V003 on the board and by whatever reads it; no framework dependency.
 *
 * Wiring: J9 pin 1 SDA, pin 2 SCL, 3.3 V logic. The board carries 4.7k
 * pull-ups to its switched 3.3 V rail and 100 R in series; J8 next to J9
 * is 5 V and GND. The board is a slave, standard mode (100 kHz), and only
 * answers while its output is on or USB is connected.
 *
 * Register access: write the register number, then read or write bytes;
 * the number advances by one per byte. A read returns a snapshot taken when
 * the read started, so two-byte values are consistent. Values are little
 * endian. Registers past the end read 0xFF.
 */
#define BATTERY_I2C_ADDRESS 0x2E
#define BATTERY_I2C_ID 0xB5
#define BATTERY_I2C_VERSION 1

enum {
    BATTERY_REG_ID = 0x00,          /* BATTERY_I2C_ID */
    BATTERY_REG_VERSION = 0x01,     /* BATTERY_I2C_VERSION */
    BATTERY_REG_STATUS = 0x02,      /* BATTERY_STATUS_* */
    BATTERY_REG_FAULT = 0x03,       /* BATTERY_FAULT_* */
    BATTERY_REG_PERCENT = 0x04,     /* 0-100; 0xFF = no valid reading */
    BATTERY_REG_TEMPERATURE = 0x05, /* cell, signed degrees C; -128 = no reading */
    BATTERY_REG_BATTERY_MV = 0x06,  /* 2 bytes */
    BATTERY_REG_USB_MV = 0x08,      /* 2 bytes */
    BATTERY_REG_SOURCE = 0x0A,      /* 0 unknown, 1 BC1.2 charger, 2 Type-C 1.5 A, 3 Type-C 3 A */
    BATTERY_REG_CHARGE_10MA = 0x0B, /* nominal charge current now, 10 mA units; 0 = not charging */
    /* 0x0C-0x0F reserved, read 0 */
    BATTERY_REG_CHARGE_LIMIT = 0x10,/* R/W percent: 50-90, or 100 = full (default) */
    BATTERY_REG_CHARGE_RATE = 0x11, /* R/W 0 = 0.45 A (default), 1 = 0.95 A, 2 = 1.45 A; also set by the board's button */
    BATTERY_REG_CONTROL = 0x12,     /* R/W BATTERY_CONTROL_* */
    BATTERY_REG_COMMAND = 0x13,     /* W BATTERY_COMMAND_*; reads 0 */
    BATTERY_REG_COUNT = 0x14
};

#define BATTERY_STATUS_USB_PRESENT 0x01
#define BATTERY_STATUS_CHARGING 0x02
#define BATTERY_STATUS_FULL 0x04      /* the charger finished at 4.2 V */
#define BATTERY_STATUS_AT_LIMIT 0x08  /* held at the charge limit, charger paused */
#define BATTERY_STATUS_OUTPUT_ON 0x10
#define BATTERY_STATUS_STORAGE 0x20
#define BATTERY_STATUS_VALID 0x40     /* percentage and voltages are usable */
#define BATTERY_STATUS_FAULT 0x80     /* something is set in the fault register */

#define BATTERY_FAULT_MEASUREMENT 0x01 /* ADC scan failed */
#define BATTERY_FAULT_CHARGER 0x02     /* charger set-up or supervision failed; latched */
#define BATTERY_FAULT_OUTPUT_TRIP 0x04 /* output shut down by short/overload; latched */
#define BATTERY_FAULT_TEMPERATURE 0x08 /* cell outside 0-45 C: charging waits */
#define BATTERY_FAULT_TIMER 0x10       /* charge safety timer ran out; latched */
#define BATTERY_FAULT_NO_CELL 0x20     /* USB present, no cell voltage: missing, reversed or protector lock-out */

#define BATTERY_CONTROL_STORAGE 0x01   /* hold the cell at 60 % (or the limit if lower); no standby flashes */
#define BATTERY_CONTROL_INHIBIT 0x02   /* do not charge */

#define BATTERY_COMMAND_CLEAR_FAULTS 0xC1 /* re-arm latched charger, output and timer faults */

#define BATTERY_PERCENT_UNKNOWN 0xFF
#define BATTERY_TEMPERATURE_UNKNOWN (-128)
#endif
