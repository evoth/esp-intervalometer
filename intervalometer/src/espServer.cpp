#include "espServer.h"
#include "camera.h"
#include "clock.h"
#include "platform.h"
#include "resources.h"
#include "status.h"

void ESPServer::initAP() {
  // No saved credentials or station mode, since we only host a network
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);

  // Last 3 bytes of the MAC address differentiate multiple devices
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  String ssid = BOARD_NAME "_AP_" + mac.substring(6);
  const char* password = "defgecd7";

  Serial.print("Starting soft-AP... ");
  Serial.println(WiFi.softAP(ssid.c_str(), password) ? ssid : "failed!");

  Serial.print("Soft-AP IP address: ");
  Serial.println(WiFi.softAPIP());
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
      pushRequest({Request::Status, ""});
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
        pushRequest({Request::Message, partialMsg});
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
  initAP();
  initWebServer();
  initWebSocketServer();
}

// Execute command from a WebSocket or serial message
void ESPServer::processMessage(const String& text) {
  JsonDocument msg;
  if (deserializeJson(msg, text))
    return;

  String command = msg["command"];

  if (command == "setTime") {
    setEspTime(msg);
  } else if (command == "connect") {
    intervalometer.camera.connect(msg);
  } else if (command == "start") {
    intervalometer.start(msg);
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
    if (request.type == Request::Status)
      sendStatus();
    else
      processMessage(request.text);
  }

  // Frees clients that disconnected or exceed the limit
  if (millis() - lastCleanup >= 1000) {
    lastCleanup = millis();
    webSocket.cleanupClients();
  }

  intervalometer.loop();
}