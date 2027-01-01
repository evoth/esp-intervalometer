#ifndef ESP_INT_CLOCK_H
#define ESP_INT_CLOCK_H

#include <ArduinoJson.h>

// Milliseconds since epoch, or since boot if the clock hasn't been set
extern int64_t epochMillis();

// Whether the clock has been set since booting
extern bool clockIsSet();

// Returns false if the time isn't valid
extern bool setEspTime(JsonDocument doc);

#endif
