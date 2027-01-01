#include "scheduler.h"
#include <algorithm>
#include "clock.h"
#include "status.h"

static const char* SCHEDULES_PATH = "/schedules.json";
static const size_t MAX_SCHEDULES = 16;
static const int MINUTES_PER_DAY = 24 * 60;
// Anything that's later than this is skipped instead, e.g. if the clock was just
// set after the board was off
static const int MAX_MINUTES_LATE = 5;
// Prevents running twice when an hour repeats because of daylight saving time
static const int64_t MIN_SECONDS_BETWEEN_RUNS = 2 * 60 * 60;

static bool isOnDay(const Schedule& schedule, int64_t localDay) {
  // January 1st, 1970 was a Thursday
  return schedule.days & (1 << ((localDay + 4) % 7));
}

void Scheduler::begin() {
  JsonDocument doc;
  if (!storage.read(SCHEDULES_PATH, doc))
    return;
  for (JsonVariant item : doc["schedules"].as<JsonArray>()) {
    schedules.push_back({item["id"].as<String>(),
                         item["sequenceId"].as<String>(), item["minutes"],
                         item["days"], item["enabled"]});
  }
}

bool Scheduler::write() {
  JsonDocument doc;
  doc["version"] = 1;
  JsonArray list = doc["schedules"].to<JsonArray>();
  for (const Schedule& schedule : schedules) {
    JsonObject item = list.add<JsonObject>();
    item["id"] = schedule.id;
    item["sequenceId"] = schedule.sequenceId;
    item["minutes"] = schedule.minutes;
    item["days"] = schedule.days;
    item["enabled"] = schedule.enabled;
  }
  return storage.write(SCHEDULES_PATH, doc);
}

std::vector<size_t> Scheduler::getDue() {
  std::vector<size_t> due;
  if (!clockIsSet() || !timezoneIsSet())
    return due;

  int64_t now = epochMillis() / 1000;
  int64_t utc = now / 60;
  int64_t local = utc + getUTCOffset(now);
  int64_t elapsed = utc - lastUTC;
  if (elapsed <= 0 && elapsed >= -MAX_MINUTES_LATE)
    return due;

  if (elapsed > 0 && elapsed <= MAX_MINUTES_LATE) {
    for (size_t i = 0; i < schedules.size(); i++) {
      Schedule& schedule = schedules[i];
      if (!schedule.enabled ||
          (schedule.lastRun > 0 &&
           now - schedule.lastRun < MIN_SECONDS_BETWEEN_RUNS))
        continue;
      // Usually one minute, but times that are skipped by daylight saving time
      // are also included
      for (int64_t minute = lastLocal + 1; minute <= local; minute++) {
        if (minute % MINUTES_PER_DAY == schedule.minutes &&
            isOnDay(schedule, minute / MINUTES_PER_DAY)) {
          schedule.lastRun = now;
          due.push_back(i);
          break;
        }
      }
    }
  }
  lastUTC = utc;
  lastLocal = local;
  return due;
}

// Returns seconds since epoch, or 0 if it's not known
int64_t Scheduler::getNextRun(const Schedule& schedule) {
  if (!clockIsSet() || !timezoneIsSet() || !schedule.enabled)
    return 0;
  int64_t now = epochMillis() / 1000;
  int64_t today = (now / 60 + getUTCOffset(now)) / MINUTES_PER_DAY;
  for (int64_t day = today; day <= today + 7; day++) {
    if (!isOnDay(schedule, day))
      continue;
    int64_t local = (day * MINUTES_PER_DAY + schedule.minutes) * 60;
    int64_t time = local - getUTCOffset(now) * 60;
    // The offset could be different by then
    time = local - getUTCOffset(time) * 60;
    if (time > now)
      return time;
  }
  return 0;
}

void Scheduler::describe(JsonDocument& doc) {
  JsonArray list = doc["schedules"].to<JsonArray>();
  for (const Schedule& schedule : schedules) {
    JsonObject item = list.add<JsonObject>();
    item["id"] = schedule.id;
    item["sequenceId"] = schedule.sequenceId;
    item["minutes"] = schedule.minutes;
    item["days"] = schedule.days;
    item["enabled"] = schedule.enabled;
    item["nextRun"] = getNextRun(schedule);
    item["lastRun"] = schedule.lastRun;
    item["lastResult"] = schedule.lastResult;
  }
}

void Scheduler::save(JsonDocument& msg) {
  Schedule schedule = {msg["id"] | "", msg["sequenceId"] | "",
                       msg["minutes"] | -1, msg["days"] | 0,
                       msg["enabled"] | true};
  bool sequenceExists = std::any_of(
      storage.sequences.begin(), storage.sequences.end(),
      [&](const SavedSequence& s) { return s.id == schedule.sequenceId; });
  if (!Storage::isValidId(schedule.id) || !sequenceExists ||
      schedule.minutes < 0 || schedule.minutes >= MINUTES_PER_DAY ||
      schedule.days < 1 || schedule.days > 127) {
    statusCode = 400;
    snprintf(statusMsg, sizeof(statusMsg),
             "Schedule needs a saved sequence, a time, and at least one day.");
    return;
  }

  std::vector<Schedule> previous = schedules;
  auto existing =
      std::find_if(schedules.begin(), schedules.end(),
                   [&](const Schedule& s) { return s.id == schedule.id; });
  if (existing != schedules.end()) {
    *existing = schedule;
  } else if (schedules.size() >= MAX_SCHEDULES) {
    statusCode = 507;
    snprintf(statusMsg, sizeof(statusMsg), "There can be up to %u schedules.",
             (unsigned)MAX_SCHEDULES);
    return;
  } else {
    schedules.push_back(schedule);
  }

  if (!write()) {
    schedules = previous;
    statusCode = 507;
    snprintf(statusMsg, sizeof(statusMsg),
             "Could not save schedule. The storage may be full.");
    return;
  }
  statusCode = 200;
  snprintf(statusMsg, sizeof(statusMsg), "Saved schedule.");
}

void Scheduler::remove(const String& id) {
  size_t previousSize = schedules.size();
  schedules.erase(std::remove_if(schedules.begin(), schedules.end(),
                                 [&](const Schedule& s) { return s.id == id; }),
                  schedules.end());
  bool isFound = schedules.size() != previousSize;
  if (isFound)
    write();
  statusCode = isFound ? 200 : 404;
  snprintf(statusMsg, sizeof(statusMsg),
           isFound ? "Deleted schedule." : "Could not find schedule.");
}

void Scheduler::removeForSequence(const String& sequenceId) {
  size_t previousSize = schedules.size();
  schedules.erase(
      std::remove_if(
          schedules.begin(), schedules.end(),
          [&](const Schedule& s) { return s.sequenceId == sequenceId; }),
      schedules.end());
  if (schedules.size() != previousSize)
    write();
}
