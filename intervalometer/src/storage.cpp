#include "storage.h"
#include <LittleFS.h>
#include <algorithm>
#include "status.h"

static const int FORMAT_VERSION = 1;
static const char* SEQUENCES_DIR = "/sequences";
static const char* TEMP_PATH = "/temp.json";
static const size_t MAX_ID_LENGTH = 16;
static const size_t MAX_NAME_LENGTH = 64;

static String sequencePath(const String& id) {
  return String(SEQUENCES_DIR) + "/" + id + ".json";
}

bool Storage::isValidId(const String& id) {
  if (id.length() == 0 || id.length() > MAX_ID_LENGTH)
    return false;
  for (char c : id) {
    if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9'))
      return false;
  }
  return true;
}

void Storage::begin() {
#if defined(ESP32)
  mounted = LittleFS.begin(true);
#else
  mounted = LittleFS.begin();
#endif
  if (!mounted) {
    Serial.println("Could not mount file system, so nothing will be saved.");
    return;
  }
  LittleFS.mkdir(SEQUENCES_DIR);
  listSequences();
}

bool Storage::read(const String& path,
                   JsonDocument& doc,
                   const JsonDocument& filter) {
  doc.clear();
  if (!mounted || !LittleFS.exists(path))
    return false;
  File file = LittleFS.open(path, "r");
  if (!file)
    return false;
  DeserializationError error =
      filter.isNull()
          ? deserializeJson(doc, file)
          : deserializeJson(doc, file, DeserializationOption::Filter(filter));
  file.close();
  if (error)
    doc.clear();
  return !error;
}

// Writes to a temporary file first, so that losing power or running out of space
// can't damage the existing file
bool Storage::write(const String& path, const JsonDocument& doc) {
  if (!mounted)
    return false;
  File file = LittleFS.open(TEMP_PATH, "w");
  if (!file)
    return false;
  size_t written = serializeJson(doc, file);
  file.close();

  // Writes are buffered, so check what actually ended up in the file
  file = LittleFS.open(TEMP_PATH, "r");
  size_t size = file ? file.size() : 0;
  file.close();

  if (size == 0 || size != written || size != measureJson(doc) ||
      !LittleFS.rename(TEMP_PATH, path)) {
    LittleFS.remove(TEMP_PATH);
    return false;
  }
  return true;
}

void Storage::remove(const String& path) {
  if (mounted && LittleFS.exists(path))
    LittleFS.remove(path);
}

void Storage::listSequences() {
  sequences.clear();

  std::vector<String> ids;
#if defined(ESP32)
  File dir = LittleFS.open(SEQUENCES_DIR);
  while (File file = dir.openNextFile()) {
    ids.push_back(file.name());
  }
#else
  Dir dir = LittleFS.openDir(SEQUENCES_DIR);
  while (dir.next()) {
    ids.push_back(dir.fileName());
  }
#endif

  // Only the name is needed, so skip the rest to save memory
  JsonDocument filter;
  filter["name"] = true;
  for (String& id : ids) {
    id.replace(".json", "");
    File file = LittleFS.open(sequencePath(id), "r");
    JsonDocument doc;
    if (file &&
        !deserializeJson(doc, file, DeserializationOption::Filter(filter)))
      sequences.push_back({id, doc["name"].as<String>()});
    file.close();
  }

  std::sort(sequences.begin(), sequences.end(),
            [](const SavedSequence& a, const SavedSequence& b) {
              return a.name.compareTo(b.name) < 0;
            });
}

bool Storage::loadSequence(const String& id,
                           JsonDocument& doc,
                           bool onlyActions) {
  JsonDocument filter;
  filter["name"] = true;
  filter["actions"] = true;
  filter["sequence"] = !onlyActions;
  if (!isValidId(id) || !read(sequencePath(id), doc, filter)) {
    statusCode = 404;
    snprintf(statusMsg, sizeof(statusMsg), "Could not find saved sequence.");
    return false;
  }
  statusCode = 200;
  snprintf(statusMsg, sizeof(statusMsg), "Loaded sequence '%s'.",
           doc["name"].as<String>().c_str());
  return true;
}

void Storage::saveSequence(const String& id,
                           const String& name,
                           JsonDocument& msg) {
  if (!isValidId(id) || name.length() == 0 || name.length() > MAX_NAME_LENGTH ||
      !msg["actions"].is<JsonArray>() || !msg["sequence"].is<JsonArray>()) {
    statusCode = 400;
    snprintf(statusMsg, sizeof(statusMsg),
             "Sequence needs a valid ID and a name of up to %u characters.",
             (unsigned)MAX_NAME_LENGTH);
    return;
  }

  // Long sequences barely fit in memory on the ESP8266, so reuse the message
  // instead of making a copy
  msg.remove("command");
  msg["version"] = FORMAT_VERSION;

  if (!write(sequencePath(id), msg)) {
    statusCode = 507;
    snprintf(statusMsg, sizeof(statusMsg),
             "Could not save sequence. The storage may be full.");
    return;
  }

  listSequences();
  statusCode = 200;
  snprintf(statusMsg, sizeof(statusMsg), "Saved sequence '%s'.", name.c_str());
}

void Storage::deleteSequence(const String& id) {
  if (!mounted || !isValidId(id) || !LittleFS.remove(sequencePath(id))) {
    statusCode = 404;
    snprintf(statusMsg, sizeof(statusMsg), "Could not find saved sequence.");
    return;
  }
  listSequences();
  statusCode = 200;
  snprintf(statusMsg, sizeof(statusMsg), "Deleted sequence.");
}
