#include "clock.h"
#include "platform.h"
#include "status.h"

static int64_t epochOffset = 0;

int64_t epochMillis() {
  return (int64_t)millis64() + epochOffset;
}

// Sets internal clock from "sec" since epoch and "ms" milliseconds
void setEspTime(JsonDocument doc) {
  int64_t sec = doc["sec"];
  int64_t ms = doc["ms"];
  epochOffset = sec * 1000 + ms - (int64_t)millis64();

  statusCode = 200;
  snprintf(statusMsg, sizeof(statusMsg), BOARD_NAME " clock set successfully.");
}
