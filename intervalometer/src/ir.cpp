// The RC-1 signal is two short bursts of a ~32.7 kHz carrier. The length of the
// gap between them selects immediate or delayed release.
// Based on: https://r6500.blogspot.com/2014/11/canon-ir-trigger.html

#include "ir.h"
#include <cstring>
#include "status.h"

// Carrier timing is in half microseconds since the low time is 15.5 us
static const uint32_t TICKS_PER_MICRO = 2;
static const uint32_t CARRIER_HIGH_TICKS = 30;
static const uint32_t CARRIER_LOW_TICKS = 31;
static const int PULSES_PER_BURST = 16;
static const uint32_t IMMEDIATE_GAP_MICROS = 7330;
static const uint32_t DELAYED_GAP_MICROS = 5360;

#if defined(ESP32)

#include <driver/rmt.h>

static const rmt_channel_t CHANNEL = RMT_CHANNEL_0;

void IR::begin() {
  rmt_config_t config = RMT_DEFAULT_CONFIG_TX((gpio_num_t)ledPin, CHANNEL);
  // 80 MHz source clock
  config.clk_div = 80 / TICKS_PER_MICRO;
  // The carrier is spelled out pulse by pulse for an exact pulse count
  config.tx_config.carrier_en = false;
  config.tx_config.idle_output_en = true;
  config.tx_config.idle_level = RMT_IDLE_LEVEL_LOW;

  ready = rmt_config(&config) == ESP_OK &&
          rmt_driver_install(CHANNEL, 0, 0) == ESP_OK;
}

bool IR::send(uint32_t gapMicros) {
  rmt_item32_t items[2 * PULSES_PER_BURST];
  for (rmt_item32_t& item : items) {
    item.level0 = 1;
    item.duration0 = CARRIER_HIGH_TICKS;
    item.level1 = 0;
    item.duration1 = CARRIER_LOW_TICKS;
  }
  // Durations are 15 bits, so the gap fits in the first burst's last low period
  items[PULSES_PER_BURST - 1].duration1 += gapMicros * TICKS_PER_MICRO;

  return rmt_write_items(CHANNEL, items, 2 * PULSES_PER_BURST, true) == ESP_OK;
}

#elif defined(ESP8266)

static const uint32_t CYCLES_PER_TICK = F_CPU / 1000000 / TICKS_PER_MICRO;

static inline __attribute__((always_inline)) void waitUntil(uint32_t cycle) {
  while ((int32_t)(ESP.getCycleCount() - cycle) < 0) {
  }
}

// Every edge is scheduled relative to the start so that errors don't add up.
// Runs from RAM with interrupts off (~0.5 ms) so that Wi-Fi can't stretch pulses.
// Returns the cycle at which the burst ended.
static uint32_t IRAM_ATTR burst(uint8_t ledPin) {
  noInterrupts();
  uint32_t next = ESP.getCycleCount();
  for (int i = 0; i < PULSES_PER_BURST; i++) {
    digitalWrite(ledPin, HIGH);
    next += CARRIER_HIGH_TICKS * CYCLES_PER_TICK;
    waitUntil(next);
    digitalWrite(ledPin, LOW);
    next += CARRIER_LOW_TICKS * CYCLES_PER_TICK;
    waitUntil(next);
  }
  interrupts();
  return next;
}

void IR::begin() {
  digitalWrite(ledPin, LOW);
  pinMode(ledPin, OUTPUT);
  ready = true;
}

bool IR::send(uint32_t gapMicros) {
  uint32_t burstEnd = burst(ledPin);
  waitUntil(burstEnd + gapMicros * TICKS_PER_MICRO * CYCLES_PER_TICK);
  burst(ledPin);
  return true;
}

#endif

void IR::trigger(IRMode mode) {
  bool delayed = mode == IRMode::Delayed;

  if (!ready || !send(delayed ? DELAYED_GAP_MICROS : IMMEDIATE_GAP_MICROS)) {
    statusCode = 500;
    snprintf(statusMsg, sizeof(statusMsg), "Could not send IR signal on pin %d.",
             ledPin);
    return;
  }

  statusCode = 200;
  snprintf(statusMsg, sizeof(statusMsg), "Successfully sent %s IR trigger.",
           delayed ? "delayed" : "immediate");
}

IRMode parseIRMode(const char* mode) {
  return mode && strcmp(mode, "delayed") == 0 ? IRMode::Delayed
                                              : IRMode::Immediate;
}
