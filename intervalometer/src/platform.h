#ifndef ESP_INT_PLATFORM_H
#define ESP_INT_PLATFORM_H

// Differences between the supported boards' Arduino cores

#include <Arduino.h>

#if defined(ESP32)
#include <HTTPClient.h>
#include <WiFi.h>
#define BOARD_NAME "ESP32"
#elif defined(ESP8266)
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#define BOARD_NAME "ESP8266"
#else
#error "Only ESP8266 and ESP32 boards are supported."
#endif

// Size of the largest piece of memory that can be allocated
inline size_t getMaxAlloc() {
#if defined(ESP32)
  return ESP.getMaxAllocHeap();
#else
  return ESP.getMaxFreeBlockSize();
#endif
}

// Milliseconds since boot, without the 49 day rollover of millis()
inline uint64_t millis64() {
#if defined(ESP32)
  return esp_timer_get_time() / 1000;
#else
  return micros64() / 1000;
#endif
}

#endif
