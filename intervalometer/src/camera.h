#ifndef ESP_INT_CAMERA_H
#define ESP_INT_CAMERA_H

#include <ArduinoJson.h>
#include "platform.h"

class CCAPI {
 public:
  char cameraIP[32] = "";
  bool connected = false;
  bool shutterIsPressed = false;

  // Sets the address to use for requests, without connecting
  void setIP(const char* ip);
  void connect(JsonDocument doc);
  int request(const char* method, const char* url, const char* body = "");
  void triggerShutter();
  void pressShutter();
  void releaseShutter();
  void executeAction(String name, String method, String url, JsonVariantConst body);

 private:
  char apiUrl[64] = "";
  const char* apiUrlTemplate = "http://%s:8080/ccapi";
  WiFiClient client;
  HTTPClient http;
};

#endif
