#ifndef ESP_INT_NETWORK_H
#define ESP_INT_NETWORK_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <functional>
#include "storage.h"

// Hosts the board's own network, and optionally joins another one alongside it.
//
// Both share one radio, and searching for a network interrupts the board's own
// network (and so the camera). Because of this, it gives up quickly if the saved
// network isn't there, and only tries again occasionally while nothing is running.
class Network {
 public:
  Network(Storage& storage, std::function<void()> onChange)
      : storage(storage), onChange(onChange) {}

  void begin();
  // Shouldn't interrupt the camera if busy
  void loop(bool isBusy);

  // These set the status code and message
  void scan(bool isBusy);
  void join(const String& ssid, const String& password, bool isBusy);
  void forget();

  // Describes the connection, without including the password
  void describe(JsonDocument& doc);

 private:
  enum State { Off, Connecting, Connected, Failed };

  Storage& storage;
  std::function<void()> onChange;
  State state = Off;
  String error;
  // Network that's being used or joined
  String ssid;
  String password;
  // Only saved once it works
  bool isSaved = false;
  unsigned long attemptTime = 0;
  bool retryNow = false;
  bool isScanning = false;
  unsigned long scanTime = 0;
  JsonDocument networks;

  bool loadSaved();
  void connect();
  void fail(const String& message);
  void finishConnecting();
  void startMDNS();
  void finishScan(int count);
};

#endif
