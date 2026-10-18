#include "battery_link.h"

static constexpr uint8_t PIN_LINK_EN = 21;           // R34 to the Q2/Q3 gates; R33 pulls them low
static constexpr unsigned long RETRY_MS = 5000;      // how often to look for a battery board
static constexpr uint8_t MAX_FAILS = 3;              // missed reads before the link is opened

static TwoWire *bus = nullptr;
static BatteryI2c *battery = nullptr;
static BatteryState state = {};
static bool linkClosed = false;
static bool connected = false;
static uint8_t fails = 0;
static unsigned long lastAttemptMs = 0;
static bool attempted = false;

static void setLink(bool closed) {
  digitalWrite(PIN_LINK_EN, closed ? HIGH : LOW);
  linkClosed = closed;
  delay(2);   // gates through 1k, lines through the pull-ups: let both settle before the next transfer
}

static void openLink(const char *why) {
  if (connected) Serial.printf("[BAT] Link opened: %s\n", why);
  setLink(false);
  connected = false;
  fails = 0;
  lastAttemptMs = millis();
}

void battery_link_begin(TwoWire &wire) {
  // GPIO21 is UART0 TX out of reset (the ROM boot log idles it high, which closes the
  // link). Taking it as a plain output also detaches the UART from the pin.
  pinMode(PIN_LINK_EN, OUTPUT);
  digitalWrite(PIN_LINK_EN, LOW);
  bus = &wire;
  static BatteryI2c reader(wire);
  battery = &reader;
}

void battery_link_poll(bool sensorBusOk) {
  if (!battery) return;
  unsigned long now = millis();

  if (!linkClosed) {
    if (attempted && now - lastAttemptMs < RETRY_MS) return;
    attempted = true;
    lastAttemptMs = now;
    setLink(true);
    if (battery->probe() && battery->read(state)) {
      connected = true;
      fails = 0;
      Serial.printf("[BAT] Battery board connected: %d%%, %u mV\n", state.percent, state.batteryMv);
    } else {
      setLink(false);   // nothing there, or it is switched off: keep it off the sensor bus
    }
    return;
  }

  if (!sensorBusOk) {   // never let the battery link cost a sensor reading
    openLink("a sensor stopped answering");
    return;
  }
  if (battery->read(state)) {
    fails = 0;
  } else if (++fails >= MAX_FAILS) {
    openLink("battery board stopped answering");
  }
}

bool battery_link_connected() { return connected; }
const BatteryState &battery_link_state() { return state; }
int battery_link_percent() { return connected ? state.percent : -1; }
