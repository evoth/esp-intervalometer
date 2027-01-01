#include "espServer.h"
#include "camera.h"
#include "clock.h"
#include "platform.h"
#include "resources.h"
#include "status.h"

// The network libraries restart the board if they run out of memory, so always
// leave them some
static const size_t RESERVED_MEMORY = 5 * 1024;

static bool hasMemory(size_t size) {
  return getMaxAlloc() > size + 256 &&
         ESP.getFreeHeap() > size + RESERVED_MEMORY;
}

void ESPServer::initWebServer() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
    req->send(200, "text/html", (const uint8_t*)indexHtml,
              strlen_P(indexHtml));
  });

  server.on("/icon.svg", HTTP_GET, [](AsyncWebServerRequest* req) {
    req->send(200, "image/svg+xml", (const uint8_t*)iconSvg,
              strlen_P(iconSvg));
  });

  server.onNotFound([](AsyncWebServerRequest* req) {
    if (req->method() == HTTP_OPTIONS) {
      // CORS OPTIONS request
      req->send(200);
    } else {
      req->send(404, "text/plain", "Not found");
    }
  });

  // CORS OPTIONS request
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", "*");
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Credentials",
                                       "true");
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Methods",
                                       "GET,HEAD,OPTIONS,POST,PUT");
  DefaultHeaders::Instance().addHeader(
      "Access-Control-Allow-Headers",
      "Access-Control-Allow-Headers, Origin,Accept, X-Requested-With, "
      "Content-Type, Access-Control-Request-Method, "
      "Access-Control-Request-Headers");

  server.begin();
}

void ESPServer::sendStatus() {
  JsonDocument status;
  status["statusCode"] = statusCode;
  status["statusMsg"] = statusMsg;
  int64_t time = epochMillis();
  status["sec"] = time / 1000;
  status["ms"] = time % 1000;
  status["clockIsSet"] = clockIsSet();
  status["millis"] = millis();
  status["cameraConnected"] = intervalometer.camera.connected;
  status["cameraIP"] = intervalometer.camera.cameraIP;
  status["isRunning"] = intervalometer.isRunning;
  status["isWaitingToStart"] = intervalometer.isWaitingToStart();
  status["isStopping"] = intervalometer.isStopping;
  status["timeUntilNext"] = intervalometer.timeUntilNext();
  status["shutterIsPressed"] = intervalometer.camera.shutterIsPressed;
  status["actionIndex"] = intervalometer.actionIndex;
  JsonArray loopsArray = status["loops"].to<JsonArray>();
  for (const Loop& loop : intervalometer.loops) {
    JsonObject obj = loopsArray.add<JsonObject>();
    obj["startIndex"] = loop.startIndex;
    obj["startTime"] = loop.startTime;
    obj["cycleTime"] = loop.cycleTime;
    obj["duration"] = loop.duration;
    obj["repetitions"] = loop.repetitions;
    obj["completedReps"] = loop.completedReps;
  }
  isStatusPending = !send(status);
  lastStatusTime = millis();
}

bool ESPServer::send(const JsonDocument& doc, uint32_t clientId) {
  // Add the actions to the status separately, since copying them into the
  // document would take a lot of memory
  static const char PREFIX[] = "{\"actions\":";
  const size_t prefixLength = sizeof(PREFIX) - 1;
  bool addActions = doc["statusMsg"].is<const char*>();
  size_t start =
      addActions ? prefixLength + measureJson(intervalometer.actions()) : 0;
  size_t length = start + measureJson(doc);

  if (!hasMemory(length)) {
    Serial.println("Not enough memory to send message.");
    return false;
  }
  auto buffer = std::make_shared<std::vector<uint8_t>>(length);
  char* text = (char*)buffer->data();
  serializeJson(doc, text + start, length - start);
  if (addActions) {
    memcpy(text, PREFIX, prefixLength);
    char replaced = text[start];
    serializeJson(intervalometer.actions(), text + prefixLength,
                  start - prefixLength);
    // Joins the two objects
    text[start] = replaced == '{' ? ',' : replaced;
  }

  if (clientId != 0) {
    webSocket.text(clientId, buffer);
    return true;
  }
  Serial.write(buffer->data(), length);
  Serial.println();
  if (webSocket.count() > 0)
    webSocket.textAll(buffer);
  return true;
}

void ESPServer::initWebSocketServer() {
  webSocket.onEvent([this](AsyncWebSocket* server, AsyncWebSocketClient* client,
                           AwsEventType type, void* arg, uint8_t* data,
                           size_t len) {
    onWebSocketEvent(client, type, arg, data, len);
  });
  webSocketServer.addHandler(&webSocket);
  webSocketServer.begin();
}

void ESPServer::onWebSocketEvent(AsyncWebSocketClient* client,
                                 AwsEventType type,
                                 void* arg,
                                 uint8_t* data,
                                 size_t len) {
  switch (type) {
    case WS_EVT_CONNECT:
      pushRequest({Request::Status, "", client->id()});
      break;
    case WS_EVT_DISCONNECT:
      partialMsgs.erase(client->id());
      break;
    case WS_EVT_DATA: {
      // Long messages (e.g. large sequences) arrive in multiple pieces
      AwsFrameInfo* info = (AwsFrameInfo*)arg;
      if (info->message_opcode != WS_TEXT)
        break;
      PartialMessage& partial = partialMsgs[client->id()];
      // Not checking info->num since it's also 0 for the last frame of a message
      if (info->opcode != WS_CONTINUATION && info->index == 0)
        partial = PartialMessage();
      // Reserve memory for the whole frame, since growing it with each piece can
      // temporarily take twice as much
      if (info->index == 0 && !partial.isTooLong) {
        size_t length = partial.text.length() + info->len;
        partial.isTooLong = !hasMemory(length) || !partial.text.reserve(length);
      }
      if (!partial.isTooLong)
        partial.isTooLong = !partial.text.concat((const char*)data, len);
      if (partial.isTooLong)
        partial.text = String();
      if (info->final && info->index + len == info->len) {
        pushRequest({partial.isTooLong ? Request::TooLong : Request::Message,
                     std::move(partial.text), client->id()});
        partialMsgs.erase(client->id());
      }
    } break;
    default:
      break;
  }
}

void ESPServer::pushRequest(Request request) {
#if defined(ESP32)
  std::lock_guard<std::mutex> lock(requestsMutex);
#endif
  requests.push_back(std::move(request));
}

// Returns false if there are no requests
bool ESPServer::popRequest(Request& request) {
#if defined(ESP32)
  std::lock_guard<std::mutex> lock(requestsMutex);
#endif
  if (requests.empty())
    return false;
  request = std::move(requests.front());
  requests.pop_front();
  return true;
}

void ESPServer::initServer() {
  intervalometer.ir.begin();
  storage.begin();
  scheduler.begin();
  restoreState();
  network.begin();
  initWebServer();
  initWebSocketServer();

  if (isArmed)
    intervalometer.resume();
}

// Files containing the last used settings and sequence
static const char* SETTINGS_PATH = "/settings.json";
static const char* LAST_SEQUENCE_PATH = "/last-sequence.json";
static const char* ARMED_PATH = "/armed.json";
static const char* TIMEZONE_PATH = "/timezone.json";

// Restores what was in use before the board restarted. The sequence isn't started,
// unless it was still waiting for its start time.
void ESPServer::restoreState() {
  JsonDocument doc;
  if (storage.read(SETTINGS_PATH, doc)) {
    const char* cameraIP = doc["cameraIP"] | "";
    if (cameraIP[0] != '\0')
      intervalometer.camera.setIP(cameraIP);
  }
  if (storage.read(LAST_SEQUENCE_PATH, doc)) {
    intervalometer.load(doc);
  }
  isArmed = storage.read(ARMED_PATH, doc);
  if (storage.read(TIMEZONE_PATH, doc))
    setTimezone(doc);
}

void ESPServer::connectCamera(JsonDocument& msg) {
  String previousIP = intervalometer.camera.cameraIP;
  intervalometer.camera.connect(msg);

  // Only write when something changed, to avoid wearing out the flash
  if (previousIP != intervalometer.camera.cameraIP) {
    JsonDocument settings;
    storage.read(SETTINGS_PATH, settings);
    settings["cameraIP"] = intervalometer.camera.cameraIP;
    storage.write(SETTINGS_PATH, settings);
  }
}

void ESPServer::startSequence(JsonDocument& msg) {
  // Save before starting so that it doesn't affect the timing
  bool changed = intervalometer.sequence() !=
                     msg["sequence"].as<JsonVariantConst>() ||
                 intervalometer.actions() !=
                     msg["actions"].as<JsonVariantConst>();
  if (changed && msg["sequence"].size() > 0) {
    // Includes some other values, but making a copy could run out of memory
    storage.write(LAST_SEQUENCE_PATH, msg);
  }
  setArmed(msg["sequence"][0]["timeMode"] == "at date/time");
  intervalometer.start(msg);
}

void ESPServer::setArmed(bool armed) {
  if (armed && !isArmed) {
    JsonDocument doc;
    doc["armed"] = true;
    storage.write(ARMED_PATH, doc);
  } else if (!armed && isArmed) {
    storage.remove(ARMED_PATH);
  }
  isArmed = armed;
}

void ESPServer::setTime(JsonDocument& msg, uint32_t clientId) {
  // Time from the internet is more accurate than the device with the page
  bool success = clientId != 0 && clockIsSynced() ? true : setEspTime(msg);
  if (setTimezone(msg)) {
    JsonDocument timezone;
    for (const char* key :
         {"utcOffset", "nextUTCOffset", "nextUTCOffsetTime"})
      timezone[key] = msg[key];
    storage.write(TIMEZONE_PATH, timezone);
  }

  // The page does this whenever it connects, so don't replace the last status
  // message (which could be why a sequence failed)
  if (clientId == 0) {
    statusCode = success ? 200 : 400;
    snprintf(statusMsg, sizeof(statusMsg), "%s",
             success ? BOARD_NAME " clock set successfully."
                     : "Time is missing or invalid.");
  }
  sendSchedules();
}

// Starts saved sequences that are due
void ESPServer::runSchedules() {
  std::vector<size_t> due = scheduler.getDue();
  for (size_t i : due) {
    Schedule& schedule = scheduler.schedules[i];
    JsonDocument saved;
    if (intervalometer.isRunning) {
      schedule.lastResult = "skipped";
    } else if (storage.loadSequence(schedule.sequenceId, saved, false)) {
      schedule.lastResult = "started";
      startSequence(saved);
    } else {
      schedule.lastResult = "failed";
      sendStatus();
    }
  }
  if (!due.empty())
    sendSchedules();
}

// Sends the list of saved sequences to everyone
void ESPServer::sendLibrary() {
  JsonDocument doc;
  doc["type"] = "library";
  JsonArray sequences = doc["sequences"].to<JsonArray>();
  for (const SavedSequence& sequence : storage.sequences) {
    JsonObject obj = sequences.add<JsonObject>();
    obj["id"] = sequence.id;
    obj["name"] = sequence.name;
  }
  send(doc);
}

// Sends the schedules to everyone
void ESPServer::sendSchedules() {
  JsonDocument doc;
  doc["type"] = "schedules";
  scheduler.describe(doc);
  send(doc);
}

// Sends the state of the Wi-Fi connection to everyone
void ESPServer::sendNetwork() {
  JsonDocument doc;
  doc["type"] = "wifi";
  network.describe(doc);
  send(doc);
}

// Sends a saved sequence to only the client that asked for it, since it replaces
// what they're editing
void ESPServer::sendSequence(const String& id, uint32_t clientId) {
  JsonDocument doc;
  if (!storage.loadSequence(id, doc, true))
    return;
  doc["type"] = "sequence";
  doc["id"] = id;
  send(doc, clientId);
}

// Returns false if the message isn't valid or doesn't fit in memory
bool ESPServer::parseMessage(String& text, JsonDocument& msg) {
  DeserializationError error = deserializeJson(msg, text);
  size_t length = text.length();
  // Free up memory for executing the command
  text = String();

  // There also has to be enough to send the status, which includes the actions
  bool isTooLong = error == DeserializationError::NoMemory ||
                   error == DeserializationError::IncompleteInput ||
                   (!error && !hasMemory(length / 2));
  if (isTooLong) {
    msg.clear();
    reportTooLong();
  }
  return !error && !isTooLong;
}

void ESPServer::reportTooLong() {
  statusCode = 507;
  snprintf(statusMsg, sizeof(statusMsg),
           "Message was incomplete or too long. Try using fewer actions.");
  sendStatus();
}

// Execute command from a WebSocket or serial message
void ESPServer::processMessage(String text, uint32_t clientId) {
  JsonDocument msg;
  if (!parseMessage(text, msg))
    return;

  String command = msg["command"];

  if (command == "setTime") {
    setTime(msg, clientId);
  } else if (command == "connect") {
    connectCamera(msg);
  } else if (command == "start") {
    startSequence(msg);
  } else if (command == "startSaved") {
    JsonDocument saved;
    if (storage.loadSequence(msg["id"], saved, false))
      startSequence(saved);
  } else if (command == "loadSequence") {
    sendSequence(msg["id"], clientId);
  } else if (command == "saveSequence") {
    storage.saveSequence(msg["id"], msg["name"], msg);
    sendLibrary();
  } else if (command == "deleteSequence") {
    storage.deleteSequence(msg["id"]);
    if (statusCode == 200)
      scheduler.removeForSequence(msg["id"]);
    sendLibrary();
    sendSchedules();
  } else if (command == "saveSchedule") {
    scheduler.save(msg);
    sendSchedules();
  } else if (command == "deleteSchedule") {
    scheduler.remove(msg["id"]);
    sendSchedules();
  } else if (command == "scanWifi") {
    network.scan(intervalometer.isBusy());
  } else if (command == "joinWifi") {
    network.join(msg["ssid"] | "", msg["password"] | "",
                 intervalometer.isBusy());
  } else if (command == "forgetWifi") {
    network.forget();
  } else if (command == "stop") {
    intervalometer.stopAfterLast();
  } else if (command == "triggerShutter") {
    intervalometer.camera.triggerShutter();
  } else if (command == "pressShutter") {
    intervalometer.camera.pressShutter();
  } else if (command == "releaseShutter") {
    intervalometer.camera.releaseShutter();
  } else if (command == "triggerIR") {
    intervalometer.ir.trigger(parseIRMode(msg["mode"]));
  } else {
    statusCode = 0;
    snprintf(statusMsg, sizeof(statusMsg), "Unknown command.");
  }

  sendStatus();
}

void ESPServer::loop() {
  if (Serial.available())
    processMessage(Serial.readStringUntil('\n'));

  Request request;
  if (popRequest(request)) {
    if (request.type == Request::Status) {
      sendStatus();
      sendLibrary();
      sendNetwork();
      sendSchedules();
    } else if (request.type == Request::TooLong) {
      reportTooLong();
    } else {
      processMessage(std::move(request.text), request.clientId);
    }
  }

  // Memory is freed once previous messages have been received
  if (isStatusPending && millis() - lastStatusTime >= 200)
    sendStatus();

  // Frees clients that disconnected or exceed the limit
  if (millis() - lastCleanup >= 1000) {
    lastCleanup = millis();
    webSocket.cleanupClients();
  }

  network.loop(intervalometer.isBusy());
  if (updateClock()) {
    sendStatus();
    sendSchedules();
  }

  runSchedules();
  intervalometer.loop();
  if (isArmed && !intervalometer.isRunning)
    setArmed(false);
}