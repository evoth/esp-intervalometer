#ifndef ESP_INT_SERVER_H
#define ESP_INT_SERVER_H

#include <ESPAsyncWebServer.h>
#include <deque>
#include <map>
#if defined(ESP32)
#include <mutex>
#endif
#include "intervalometer.h"
#include "network.h"
#include "scheduler.h"
#include "storage.h"

class ESPServer {
 public:
  ESPServer()
      : intervalometer([this]() { sendStatus(); }),
        network(storage,
                [this]() {
                  sendNetwork();
                  sendStatus();
                }),
        scheduler(storage),
        server(80),
        webSocketServer(81),
        webSocket("/") {}

  void initServer();
  void loop();
  void sendStatus();

 private:
  Intervalometer intervalometer;
  Storage storage;
  Network network;
  Scheduler scheduler;
  AsyncWebServer server;
  AsyncWebServer webSocketServer;
  AsyncWebSocket webSocket;
  unsigned long lastCleanup = 0;
  // Whether the status still has to be sent, since there wasn't enough memory
  bool isStatusPending = false;
  unsigned long lastStatusTime = 0;
  // Whether to keep waiting for the start time of the sequence after a restart
  bool isArmed = false;

  // Partially received messages by client ID (only used in WebSocket events)
  struct PartialMessage {
    String text;
    bool isTooLong = false;
  };
  std::map<uint32_t, PartialMessage> partialMsgs;

  // WebSocket events only add to this queue, and loop() does the actual work. On
  // the ESP32 they run in a separate task, so access has to be locked.
  struct Request {
    enum { Message, TooLong, Status } type;
    String text;
    // WebSocket client that sent the message, or 0 for serial
    uint32_t clientId;
  };
  std::deque<Request> requests;
#if defined(ESP32)
  std::mutex requestsMutex;
#endif

  void initWebServer();
  void initWebSocketServer();
  void onWebSocketEvent(AsyncWebSocketClient* client,
                        AwsEventType type,
                        void* arg,
                        uint8_t* data,
                        size_t len);
  void pushRequest(Request request);
  bool popRequest(Request& request);
  // Sends to a WebSocket client, or to everyone (including serial) if it's 0
  // Returns false if there isn't enough memory
  bool send(const JsonDocument& doc, uint32_t clientId = 0);
  void processMessage(String text, uint32_t clientId = 0);
  void reportTooLong();
  bool parseMessage(String& text, JsonDocument& msg);
  void restoreState();
  void connectCamera(JsonDocument& msg);
  void startSequence(JsonDocument& msg);
  void sendLibrary();
  void sendNetwork();
  void sendSchedules();
  void setTime(JsonDocument& msg, uint32_t clientId);
  void setArmed(bool armed);
  void runSchedules();
  void sendSequence(const String& id, uint32_t clientId);
};

#endif
