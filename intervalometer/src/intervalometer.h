#ifndef ESP_INT_INTERVALOMETER_H
#define ESP_INT_INTERVALOMETER_H

#include <ArduinoJson.h>
#include <functional>
#include <vector>
#include "camera.h"
#include "ir.h"

// GPIO that drives the IR LED, set per board in platformio.ini
#ifndef IR_LED_PIN
#error "IR_LED_PIN must be defined in build_flags."
#endif

struct Loop {
  int startIndex;
  unsigned long startTime;
  unsigned long cycleTime;
  float duration;
  int repetitions;
  int completedReps;

  Loop(int startIndex, float duration, int repetitions)
      : startIndex(startIndex),
        startTime(millis()),
        cycleTime(millis()),
        duration(duration),
        repetitions(repetitions),
        completedReps(0) {}
};

class Intervalometer {
 public:
  Intervalometer(std::function<void()> sendStatus)
      : ir(IR_LED_PIN), loops(), sendStatus(sendStatus) {
    deserializeJson(
        program,
        "{\"actions\":[{\"action\":\"Trigger "
        "shutter\",\"fields\":{},\"time\":0,\"timeMode\":\"from start\"}],"
        "\"sequence\":[]}");
  }

  CCAPI camera;
  IR ir;
  bool isRunning = false;
  bool isStopping = false;
  // Actions as shown in the web interface
  JsonVariantConst actions() const { return program["actions"]; }
  // Actions to execute
  JsonVariantConst sequence() const { return program["sequence"]; }
  int actionIndex = 0;
  std::vector<Loop> loops;

  int64_t timeUntilNext();
  // Takes "actions" and "sequence" from the document without starting. The
  // document is moved, since copying could run out of memory on the ESP8266.
  void load(JsonDocument& doc);
  void start(JsonDocument& doc);
  // Continues waiting for a sequence that's loaded and starts at a certain time.
  // Won't run if that time already passed.
  void resume();
  bool startsAtTime();
  // Whether it's started, but still waiting for the time of the first action
  bool isWaitingToStart();
  // Whether using the network could interrupt something
  bool isBusy();
  void stop();
  void stopAfterLast();
  void loop();

 private:
  JsonDocument program;
  unsigned long nextTime = 0;
  // Milliseconds since epoch, which is used instead of nextTime if it isn't 0
  int64_t nextEpochTime = 0;
  bool isResumed = false;
  std::function<void()> sendStatus;

  void begin();
  void action();
};

#endif
