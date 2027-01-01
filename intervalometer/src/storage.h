#ifndef ESP_INT_STORAGE_H
#define ESP_INT_STORAGE_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>

struct SavedSequence {
  String id;
  String name;
};

// Keeps JSON documents in the board's flash, so they survive restarts.
//
// Saved sequences have a permanent ID that's separate from the name, and contain
// both the "actions" shown in the web interface and the "sequence" to execute.
// This means that they can be referred to and started without a browser.
class Storage {
 public:
  // IDs and names of saved sequences, sorted by name
  std::vector<SavedSequence> sequences;

  // IDs are used as file names, so only allow lowercase letters and digits
  static bool isValidId(const String& id);

  // Mounts the file system (formatting it the first time)
  void begin();

  // These return false and leave the document empty/file unchanged on failure
  // The filter chooses which parts to read, to save memory (everything if empty)
  bool read(const String& path,
            JsonDocument& doc,
            const JsonDocument& filter = JsonDocument());
  bool write(const String& path, const JsonDocument& doc);
  void remove(const String& path);

  // These set the status code and message
  // Includes either the "actions" to edit, or also the "sequence" to execute
  bool loadSequence(const String& id, JsonDocument& doc, bool onlyActions);
  void saveSequence(const String& id, const String& name, JsonDocument& msg);
  void deleteSequence(const String& id);

 private:
  bool mounted = false;

  void listSequences();
};

#endif
