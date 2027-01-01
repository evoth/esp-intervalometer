#ifndef ESP_INT_SCHEDULER_H
#define ESP_INT_SCHEDULER_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <functional>
#include <vector>
#include "storage.h"

// Starts a saved sequence at the same time on certain days of the week
struct Schedule {
  String id;
  String sequenceId;
  // Local time in minutes after midnight
  int minutes;
  // One bit for each day of the week, starting with Sunday as the lowest bit
  int days;
  bool enabled;

  // When it was last due (seconds since epoch) and what happened. Only kept until
  // restarting.
  int64_t lastRun;
  const char* lastResult;
};

class Scheduler {
 public:
  Scheduler(Storage& storage) : storage(storage) {}

  std::vector<Schedule> schedules;

  void begin();
  // Returns indexes of schedules that became due since the last call
  std::vector<size_t> getDue();
  void describe(JsonDocument& doc);

  // These set the status code and message
  void save(JsonDocument& msg);
  void remove(const String& id);

  void removeForSequence(const String& sequenceId);

 private:
  Storage& storage;
  // Minutes since epoch of the last check
  int64_t lastUTC = 0;
  int64_t lastLocal = 0;

  bool write();
  // Returns false if there weren't any
  bool removeIf(std::function<bool(const Schedule&)> shouldRemove);
  int64_t getNextRun(const Schedule& schedule);
};

#endif
