#include "espServer.h"
#include "camera.h"
#include "clock.h"
#include "platform.h"
#include "resources.h"
#include "status.h"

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
  status["isStopping"] = intervalometer.isStopping;
  status["timeUntilNext"] = intervalometer.timeUntilNext();
  status["shutterIsPressed"] = intervalometer.camera.shutterIsPressed;
  status["actions"] = intervalometer.actions;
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
  String statusText;
  serializeJson(status, statusText);
  Serial.println(statusText);
  webSocket.textAll(statusText);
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
      String& partialMsg = partialMsgs[client->id()];
      // Not checking info->num since it's also 0 for the last frame of a message
      if (info->opcode != WS_CONTINUATION && info->index == 0)
        partialMsg = "";
      partialMsg.concat((const char*)data, len);
      if (info->final && info->index + len == info->len) {
        pushRequest({Request::Message, partialMsg, client->id()});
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
  restoreState();
  network.begin();
  initWebServer();
  initWebSocketServer();
}

// Files containing the last used settings and sequence
static const char* SETTINGS_PATH = "/settings.json";
static const char* LAST_SEQUENCE_PATH = "/last-sequence.json";

// Restores what was in use before the board restarted, without starting anything
void ESPServer::restoreState() {
  JsonDocument doc;
  if (storage.read(SETTINGS_PATH, doc)) {
    const char* cameraIP = doc["cameraIP"] | "";
    if (cameraIP[0] != '\0')
      intervalometer.camera.setIP(cameraIP);
  }
  if (storage.read(LAST_SEQUENCE_PATH, doc)) {
    intervalometer.actions = doc["actions"];
    intervalometer.sequence = doc["sequence"];
  }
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
  bool changed = intervalometer.sequence.as<JsonVariantConst>() !=
                     msg["sequence"].as<JsonVariantConst>() ||
                 intervalometer.actions.as<JsonVariantConst>() !=
                     msg["actions"].as<JsonVariantConst>();
  if (changed && msg["sequence"].size() > 0) {
    JsonDocument last;
    last["actions"] = msg["actions"];
    last["sequence"] = msg["sequence"];
    storage.write(LAST_SEQUENCE_PATH, last);
  }
  intervalometer.start(msg);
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
  String text;
  serializeJson(doc, text);
  Serial.println(text);
  webSocket.textAll(text);
}

// Sends the state of the Wi-Fi connection to everyone
void ESPServer::sendNetwork() {
  JsonDocument doc;
  doc["type"] = "wifi";
  network.describe(doc);
  String text;
  serializeJson(doc, text);
  Serial.println(text);
  webSocket.textAll(text);
}

// Sends a saved sequence to only the client that asked for it, since it replaces
// what they're editing
void ESPServer::sendSequence(const String& id, uint32_t clientId) {
  JsonDocument doc;
  if (!storage.loadSequence(id, doc))
    return;
  doc["type"] = "sequence";
  doc["id"] = id;
  // Only needed for starting it
  doc.remove("sequence");
  String text;
  serializeJson(doc, text);
  if (clientId == 0)
    Serial.println(text);
  else
    webSocket.text(clientId, text);
}

// Execute command from a WebSocket or serial message
void ESPServer::processMessage(const String& text, uint32_t clientId) {
  JsonDocument msg;
  DeserializationError error = deserializeJson(msg, text);
  if (error) {
    // Long sequences can run out of memory, especially on the ESP8266
    if (error == DeserializationError::NoMemory ||
        error == DeserializationError::IncompleteInput) {
      statusCode = 507;
      snprintf(statusMsg, sizeof(statusMsg),
               "Message was incomplete or too long. Try using fewer actions.");
      // Free up memory for the status
      msg.clear();
      sendStatus();
    }
    return;
  }

  String command = msg["command"];

  if (command == "setTime") {
    // Time from the internet is more accurate than the device with the page
    bool success = clientId != 0 && clockIsSynced() ? true : setEspTime(msg);
    // The page does this whenever it connects, so don't replace the last status
    // message (which could be why a sequence failed)
    if (clientId == 0) {
      statusCode = success ? 200 : 400;
      snprintf(statusMsg, sizeof(statusMsg), "%s",
               success ? BOARD_NAME " clock set successfully."
                       : "Time is missing or invalid.");
    }
  } else if (command == "connect") {
    connectCamera(msg);
  } else if (command == "start") {
    startSequence(msg);
  } else if (command == "startSaved") {
    JsonDocument saved;
    if (storage.loadSequence(msg["id"], saved))
      startSequence(saved);
  } else if (command == "loadSequence") {
    sendSequence(msg["id"], clientId);
  } else if (command == "saveSequence") {
    storage.saveSequence(msg["id"], msg["name"], msg);
    sendLibrary();
  } else if (command == "deleteSequence") {
    storage.deleteSequence(msg["id"]);
    sendLibrary();
  } else if (command == "scanWifi") {
    network.scan(intervalometer.isRunning);
  } else if (command == "joinWifi") {
    network.join(msg["ssid"] | "", msg["password"] | "",
                 intervalometer.isRunning);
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
    } else {
      processMessage(request.text, request.clientId);
    }
  }

  // Frees clients that disconnected or exceed the limit
  if (millis() - lastCleanup >= 1000) {
    lastCleanup = millis();
    webSocket.cleanupClients();
  }

  network.loop(intervalometer.isRunning);
  if (updateClock())
    sendStatus();

  intervalometer.loop();
}