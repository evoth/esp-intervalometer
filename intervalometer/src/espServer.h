#ifndef ESP_INT_SERVER_H
#define ESP_INT_SERVER_H

#include <ESPAsyncWebServer.h>
#include <deque>
#include <map>
#if defined(ESP32)
#include <mutex>
#endif
#include "intervalometer.h"

class ESPServer {
 public:
  ESPServer()
      : intervalometer([this]() { sendStatus(); }),
        server(80),
        webSocketServer(81),
        webSocket("/") {}

  void initServer();
  void loop();
  void sendStatus();

 private:
  Intervalometer intervalometer;
  AsyncWebServer server;
  AsyncWebServer webSocketServer;
  AsyncWebSocket webSocket;
  unsigned long lastCleanup = 0;

  // Partially received messages by client ID (only used in WebSocket events)
  std::map<uint32_t, String> partialMsgs;

  // WebSocket events only add to this queue, and loop() does the actual work. On
  // the ESP32 they run in a separate task, so access has to be locked.
  struct Request {
    enum { Message, Status } type;
    String text;
  };
  std::deque<Request> requests;
#if defined(ESP32)
  std::mutex requestsMutex;
#endif

  void initAP();
  void initWebServer();
  void initWebSocketServer();
  void onWebSocketEvent(AsyncWebSocketClient* client,
                        AwsEventType type,
                        void* arg,
                        uint8_t* data,
                        size_t len);
  void pushRequest(Request request);
  bool popRequest(Request& request);
  void processMessage(const String& text);
};

#endif
