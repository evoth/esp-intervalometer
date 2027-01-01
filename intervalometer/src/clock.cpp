#include "clock.h"
#include "platform.h"

static int64_t epochOffset = 0;
static bool isSet = false;

// Start of 2024. Anything earlier is a missing or incorrect time.
static const int64_t MIN_EPOCH_SEC = 1704067200;

int64_t epochMillis() {
  return (int64_t)millis64() + epochOffset;
}

bool clockIsSet() {
  return isSet;
}

// Sets internal clock from "sec" since epoch and "ms" milliseconds
bool setEspTime(JsonDocument doc) {
  int64_t sec = doc["sec"];
  int64_t ms = doc["ms"];
  if (sec < MIN_EPOCH_SEC)
    return false;
  epochOffset = sec * 1000 + ms - (int64_t)millis64();
  isSet = true;
  return true;
}
