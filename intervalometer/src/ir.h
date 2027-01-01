#ifndef ESP_INT_IR_H
#define ESP_INT_IR_H

#include <Arduino.h>

enum class IRMode {
  Immediate,
  // Camera waits 2 seconds before releasing the shutter
  Delayed,
};

// Emulates the Canon RC-1 remote using an IR LED on the given pin. In bulb mode,
// one trigger opens the shutter and the next one closes it.
class IR {
 public:
  explicit IR(uint8_t ledPin) : ledPin(ledPin) {}

  // Sets up the pin. Call once from setup().
  void begin();
  // Blocks for about 8 ms while the signal is sent
  void trigger(IRMode mode = IRMode::Immediate);

 private:
  uint8_t ledPin;
  bool ready = false;

  bool send(uint32_t gapMicros);
};

// Anything other than "delayed" (including null) means immediate
IRMode parseIRMode(const char* mode);

#endif
