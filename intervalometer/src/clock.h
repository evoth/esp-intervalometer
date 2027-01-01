#ifndef ESP_INT_CLOCK_H
#define ESP_INT_CLOCK_H

#include <ArduinoJson.h>

// Milliseconds since epoch, or since boot if the clock hasn't been set
extern int64_t epochMillis();

// Whether the clock has been set since booting
extern bool clockIsSet();

// Returns false if the time isn't valid
extern bool setEspTime(JsonDocument doc);

// Sets the local time zone from "utcOffset" (minutes), and optionally the next
// time it changes from "nextUTCOffset" and "nextUTCOffsetTime" (sec since epoch).
// Returns false if it's missing or already set to the same thing.
extern bool setTimezone(JsonVariantConst doc);
extern bool timezoneIsSet();

// Minutes to add to UTC for the local time at a certain time (sec since epoch)
extern int getUTCOffset(int64_t sec);

// Whether the time recently came from the internet
extern bool clockIsSynced();

// Starts getting the time from the internet regularly
extern void startClockSync();

// Applies the time from the internet. Returns true if it was updated.
extern bool updateClock();

#endif
