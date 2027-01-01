#include "clock.h"
#include "platform.h"
#include <sys/time.h>
#include <time.h>
#if defined(ESP32)
#include <esp_sntp.h>
#else
#include <coredecls.h>
#endif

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

static bool timezoneSet = false;
static int utcOffset = 0;
static int nextUTCOffset = 0;
static int64_t nextUTCOffsetTime = 0;

bool setTimezone(JsonVariantConst doc) {
  if (!doc["utcOffset"].is<int>())
    return false;
  int offset = doc["utcOffset"];
  int nextOffset = doc["nextUTCOffset"] | offset;
  int64_t nextTime = doc["nextUTCOffsetTime"] | (int64_t)0;
  if (abs(offset) > 24 * 60 || abs(nextOffset) > 24 * 60)
    return false;
  if (timezoneSet && offset == utcOffset && nextOffset == nextUTCOffset &&
      nextTime == nextUTCOffsetTime)
    return false;
  timezoneSet = true;
  utcOffset = offset;
  nextUTCOffset = nextOffset;
  nextUTCOffsetTime = nextTime;
  return true;
}

bool timezoneIsSet() {
  return timezoneSet;
}

int getUTCOffset(int64_t sec) {
  return nextUTCOffsetTime > 0 && sec >= nextUTCOffsetTime ? nextUTCOffset
                                                           : utcOffset;
}

// The internet time is updated every hour, so this means it stopped working
static const uint64_t SYNC_EXPIRATION = 3 * 60 * 60 * 1000;
static uint64_t lastSync = 0;
// Set from another task on the ESP32
static volatile bool syncReceived = false;

bool clockIsSynced() {
  return lastSync > 0 && millis64() - lastSync < SYNC_EXPIRATION;
}

void startClockSync() {
#if defined(ESP32)
  sntp_set_time_sync_notification_cb(
      [](struct timeval* tv) { syncReceived = true; });
#else
  settimeofday_cb([](bool fromSNTP) { syncReceived = fromSNTP; });
#endif
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
}

bool updateClock() {
  if (!syncReceived)
    return false;
  syncReceived = false;
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  if (tv.tv_sec < MIN_EPOCH_SEC)
    return false;
  epochOffset =
      (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000 - (int64_t)millis64();
  isSet = true;
  lastSync = millis64();
  return true;
}
