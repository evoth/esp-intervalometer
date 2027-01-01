#include "intervalometer.h"
#include <Arduino.h>
#include "camera.h"
#include "clock.h"
#include "status.h"

// Time until next shot in milliseconds (clamped at 0)
int64_t Intervalometer::timeUntilNext() {
  if (nextEpochTime != 0) {
    // Not known until the clock is set
    int64_t remaining = clockIsSet() ? nextEpochTime - epochMillis() : 0;
    return remaining > 0 ? remaining : 0;
  }
  // Signed difference so that this works when millis() rolls over
  long remaining = (long)(nextTime - millis());
  return remaining > 0 ? remaining : 0;
}

static const char* AT_TIME = "at date/time";

bool Intervalometer::startsAtTime() {
  return sequence()[0]["timeMode"] == AT_TIME;
}

bool Intervalometer::isWaitingToStart() {
  return isRunning && nextEpochTime != 0 && actionIndex == 0 &&
         loops.size() == 1;
}

bool Intervalometer::isBusy() {
  return isRunning && !(isWaitingToStart() &&
                        (!clockIsSet() || timeUntilNext() > 60 * 1000));
}

void Intervalometer::action() {
  bool endLoop = false;

  if (actionIndex >= 0 && actionIndex < sequence().size()) {
    String actionType = sequence()[actionIndex]["actionType"];
    String actionName = sequence()[actionIndex]["actionName"];
    if (actionType == "CCAPI") {
      camera.executeAction(sequence()[actionIndex]["actionName"],
                           sequence()[actionIndex]["httpMethod"],
                           sequence()[actionIndex]["endpointUrl"],
                           sequence()[actionIndex]["body"]);
    } else if (actionType == "IR_TRIGGER") {
      ir.trigger(parseIRMode(sequence()[actionIndex]["body"]["mode"]));
    } else if (actionType == "SERIAL") {
      String actionText;
      serializeJson(sequence()[actionIndex], actionText);
      Serial.println(actionText);
      statusCode = 200;
      snprintf(statusMsg, sizeof(statusMsg),
               "Successfully sent '%s' action via serial.", actionName.c_str());
    } else if (actionType == "CONTROL") {
      if (actionName == "Loop") {
        loops.push_back(Loop(actionIndex + 1,
                             sequence()[actionIndex]["body"]["duration"],
                             sequence()[actionIndex]["body"]["repetitions"]));
        statusCode = 200;
        snprintf(statusMsg, sizeof(statusMsg), "Started loop ID=%d",
                 actionIndex + 1);
      } else if (actionName == "End loop") {
        endLoop = true;
      }
    }
  }
  actionIndex++;

  if (loops.empty()) {
    stop();
    return;
  }

  // Reaching the end of the sequence ends every loop that's still open
  while (!loops.empty() && (endLoop || actionIndex >= sequence().size())) {
    endLoop = false;
    Loop& currentLoop = loops.back();
    currentLoop.completedReps++;

    if (isStopping) {
      stop();
      return;
    }

    statusCode = 0;
    if ((currentLoop.repetitions > 0 &&
         currentLoop.completedReps >= currentLoop.repetitions) ||
        (currentLoop.duration > 0 &&
         millis() - currentLoop.startTime >= currentLoop.duration * 1000)) {
      loops.pop_back();
      snprintf(statusMsg, sizeof(statusMsg), "Ending loop...");
    } else {
      actionIndex = currentLoop.startIndex;
      currentLoop.cycleTime = millis();
      snprintf(statusMsg, sizeof(statusMsg), "Restarting loop...");
      break;
    }
  }

  if (actionIndex >= sequence().size() || loops.empty()) {
    stop();
    return;
  }

  String timeMode = sequence()[actionIndex]["timeMode"];
  // Convert before adding to millis(), since a float can't represent large
  // millisecond values exactly (timing would get worse the longer we run)
  double timeOffsetSec = sequence()[actionIndex]["time"];
  unsigned long timeOffset = timeOffsetSec > 0 ? timeOffsetSec * 1000 : 0;
  nextEpochTime = 0;
  if (timeMode == AT_TIME) {
    nextEpochTime = (int64_t)(timeOffsetSec * 1000);
  } else if (timeMode == "after previous") {
    nextTime = millis() + timeOffset;
  } else {
    nextTime = loops.back().cycleTime + timeOffset;
  }

  sendStatus();
}

void Intervalometer::load(JsonDocument& doc) {
  program = std::move(doc);
}

void Intervalometer::start(JsonDocument& doc) {
  load(doc);
  if (sequence().size() == 0) {
    stop();
    return;
  }

  isResumed = false;
  begin();
}

void Intervalometer::resume() {
  if (sequence().size() == 0 || !startsAtTime())
    return;
  isResumed = true;
  begin();
}

void Intervalometer::begin() {
  actionIndex = -1;
  nextEpochTime = 0;
  loops.clear();
  loops.push_back(Loop(0, 0, 1));

  nextTime = millis();
  isRunning = true;
  isStopping = false;

  action();
}

void Intervalometer::stop() {
  isRunning = false;
  isStopping = false;
  nextEpochTime = 0;
  statusCode = 200;
  snprintf(statusMsg, sizeof(statusMsg),
           "Intervalometer stopped successfully.");
  sendStatus();
}

void Intervalometer::stopAfterLast() {
  // Stop immediately if not running, already stopping, or not really started yet
  if (!isRunning || isStopping || isWaitingToStart()) {
    // Don't leave a bulb exposure running. This isn't possible for infrared,
    // since there's no way to know whether the shutter is open.
    bool wasPressed = isRunning && camera.shutterIsPressed;
    if (wasPressed)
      camera.releaseShutter();
    stop();
    if (wasPressed && camera.shutterIsPressed) {
      statusCode = 500;
      snprintf(statusMsg, sizeof(statusMsg),
               "Intervalometer stopped, but could not release the shutter.");
    }
    return;
  }
  isStopping = true;
  statusCode = 0;
  snprintf(statusMsg, sizeof(statusMsg),
           "Stopping intervalometer after last action...");
  sendStatus();
}

// Run in main loop
void Intervalometer::loop() {
  if (!isRunning)
    return;
  if (nextEpochTime != 0 && !clockIsSet())
    return;
  if (timeUntilNext() > 0) {
    isResumed = false;
    return;
  }

  if (nextEpochTime != 0) {
    if (isResumed && isWaitingToStart()) {
      // It may have already run, or it's too late
      stop();
      statusCode = 500;
      snprintf(statusMsg, sizeof(statusMsg),
               "Sequence didn't continue, since its start time passed while the "
               "ESP was off.");
      sendStatus();
      return;
    }
    nextEpochTime = 0;
    // If this starts the sequence or a loop cycle, then the actions after it
    // should be relative to now, instead of when we began waiting
    Loop& currentLoop = loops.back();
    if (actionIndex == currentLoop.startIndex) {
      currentLoop.cycleTime = millis();
      if (currentLoop.completedReps == 0)
        currentLoop.startTime = currentLoop.cycleTime;
    }
  }
  action();
}