#include "intervalometer.h"
#include <Arduino.h>
#include "camera.h"
#include "status.h"

// Time until next shot in milliseconds (clamped at 0)
unsigned long Intervalometer::timeUntilNext() {
  // Signed difference so that this works when millis() rolls over
  long remaining = (long)(nextTime - millis());
  return remaining > 0 ? remaining : 0;
}

void Intervalometer::action() {
  bool endLoop = false;

  if (actionIndex >= 0 && actionIndex < sequence.size()) {
    String actionType = sequence[actionIndex]["actionType"];
    String actionName = sequence[actionIndex]["actionName"];
    if (actionType == "CCAPI") {
      camera.executeAction(sequence[actionIndex]["actionName"],
                           sequence[actionIndex]["httpMethod"],
                           sequence[actionIndex]["endpointUrl"],
                           sequence[actionIndex]["body"]);
    } else if (actionType == "IR_TRIGGER") {
      ir.trigger(parseIRMode(sequence[actionIndex]["body"]["mode"]));
    } else if (actionType == "SERIAL") {
      String actionText;
      serializeJson(sequence[actionIndex], actionText);
      Serial.println(actionText);
      statusCode = 200;
      snprintf(statusMsg, sizeof(statusMsg),
               "Successfully sent '%s' action via serial.", actionName.c_str());
    } else if (actionType == "CONTROL") {
      if (actionName == "Loop") {
        loops.push_back(Loop(actionIndex + 1,
                             sequence[actionIndex]["body"]["duration"],
                             sequence[actionIndex]["body"]["repetitions"]));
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
  while (!loops.empty() && (endLoop || actionIndex >= sequence.size())) {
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

  if (actionIndex >= sequence.size() || loops.empty()) {
    stop();
    return;
  }

  String timeMode = sequence[actionIndex]["timeMode"];
  // Convert before adding to millis(), since a float can't represent large
  // millisecond values exactly (timing would get worse the longer we run)
  double timeOffsetSec = sequence[actionIndex]["time"];
  unsigned long timeOffset = timeOffsetSec > 0 ? timeOffsetSec * 1000 : 0;
  if (timeMode == "after previous") {
    nextTime = millis() + timeOffset;
  } else {
    nextTime = loops.back().cycleTime + timeOffset;
  }

  sendStatus();
}

void Intervalometer::start(JsonDocument doc) {
  actions = doc["actions"];
  sequence = doc["sequence"];
  if (sequence.size() == 0) {
    stop();
    return;
  }

  actionIndex = -1;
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
  statusCode = 200;
  snprintf(statusMsg, sizeof(statusMsg),
           "Intervalometer stopped successfully.");
  sendStatus();
}

void Intervalometer::stopAfterLast() {
  // Stop immediately if not running or already stopping
  if (!isRunning || isStopping) {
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
  if (timeUntilNext() > 0)
    return;
  action();
}