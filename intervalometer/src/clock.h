#ifndef ESP_INT_CLOCK_H
#define ESP_INT_CLOCK_H

#include <ArduinoJson.h>

// Milliseconds since epoch, or since boot if the clock hasn't been set
extern int64_t epochMillis();

extern void setEspTime(JsonDocument doc);

#endif
