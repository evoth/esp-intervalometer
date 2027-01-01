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

static Schedule fromJson(JsonVariantConst item) {
  return {item["id"] | "", item["sequenceId"] | "", item["minutes"] | -1,
          item["days"] | 0, item["enabled"] | true};
}

static void toJson(const Schedule& schedule, JsonObject item) {
  item["id"] = schedule.id;
  item["sequenceId"] = schedule.sequenceId;
  item["minutes"] = schedule.minutes;
  item["days"] = schedule.days;
  item["enabled"] = schedule.enabled;
}

void Scheduler::begin() {
  JsonDocument doc;
  if (!storage.read(SCHEDULES_PATH, doc))
    return;
  for (JsonVariantConst item : doc["schedules"].as<JsonArrayConst>())
    schedules.push_back(fromJson(item));
}

bool Scheduler::write() {
  JsonDocument doc;
  doc["version"] = 1;
  JsonArray list = doc["schedules"].to<JsonArray>();
  for (const Schedule& schedule : schedules)
    toJson(schedule, list.add<JsonObject>());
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
    toJson(schedule, item);
    item["nextRun"] = getNextRun(schedule);
    item["lastRun"] = schedule.lastRun;
    item["lastResult"] = schedule.lastResult;
  }
}

void Scheduler::save(JsonDocument& msg) {
  Schedule schedule = fromJson(msg);
  bool sequenceExists = std::any_of(
      storage.sequences.begin(), storage.sequences.end(),
      [&](const SavedSequence& s) { return s.id == schedule.sequenceId; });
  if (!Storage::isValidId(schedule.id) || !sequenceExists ||
      schedule.minutes < 0 || schedule.minutes >= MINUTES_PER_DAY ||
      schedule.days < 1 || schedule.days > 127) {
    setStatus(400,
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
    setStatus(507, "There can be up to %u schedules.", (unsigned)MAX_SCHEDULES);
    return;
  } else {
    schedules.push_back(schedule);
  }

  if (!write()) {
    schedules = previous;
    setStatus(507, "Could not save schedule. The storage may be full.");
    return;
  }
  setStatus(200, "Saved schedule.");
}

bool Scheduler::removeIf(std::function<bool(const Schedule&)> shouldRemove) {
  auto end = std::remove_if(schedules.begin(), schedules.end(), shouldRemove);
  if (end == schedules.end())
    return false;
  schedules.erase(end, schedules.end());
  write();
  return true;
}

void Scheduler::remove(const String& id) {
  if (removeIf([&](const Schedule& s) { return s.id == id; }))
    setStatus(200, "Deleted schedule.");
  else
    setStatus(404, "Could not find schedule.");
}

void Scheduler::removeForSequence(const String& sequenceId) {
  removeIf([&](const Schedule& s) { return s.sequenceId == sequenceId; });
}
