#include "camera.h"
#include <cstring>
#include "status.h"

// Helper function that sets up HTTP connection before running the "action"
// function (e.g. http.GET(), http.POST(), etc.), then runs either the success
// or failure functions depending on the returned status code.
int CCAPI::request(const char* method, const char* url, const char* body) {
  // Indicates semantic error like malformed URL
  if (!http.begin(client, url)) {
    snprintf(statusMsg, sizeof(statusMsg), "Could not connect to %s", url);
    // Same as the HTTP client's "connection failed/refused" error
    statusCode = -1;
    return statusCode;
  }

  int httpCode = 0;
  if (strcmp(method, "POST") == 0) {
    httpCode = http.POST(body);
  } else if (strcmp(method, "PUT") == 0) {
    httpCode = http.PUT(body);
  } else if (strcmp(method, "GET") == 0) {
    httpCode = http.GET();
  }

  statusCode = httpCode;

  // HTTP client error
  if (httpCode < 0) {
    snprintf(statusMsg, sizeof(statusMsg), "%s when connecting to %s",
             http.errorToString(httpCode).c_str(), url);
    http.end();
    connected = false;
    return statusCode;
  }

  // HTTP failure code
  if (httpCode != HTTP_CODE_OK) {
    if (http.getSize() > 0) {
      String payload = http.getString();
      snprintf(statusMsg, sizeof(statusMsg), "Error payload from %s: %s", url,
               payload.c_str());
    } else {
      snprintf(statusMsg, sizeof(statusMsg), "Error %d at %s", httpCode, url);
    }
    http.end();
    return statusCode;
  }

  http.end();
  return statusCode;
}

void CCAPI::setIP(const char* ip) {
  snprintf(cameraIP, sizeof(cameraIP), "%s", ip);
  snprintf(apiUrl, sizeof(apiUrl), apiUrlTemplate, cameraIP);
}

// Sends a GET request to base CCAPI URL to establish connection
void CCAPI::connect(JsonDocument doc) {
  String cameraIPTemp = doc["cameraIP"];
  setIP(cameraIPTemp.c_str());

  if (request("GET", apiUrl) != HTTP_CODE_OK) {
    connected = false;
    return;
  }

  snprintf(statusMsg, sizeof(statusMsg), "Successfully connected to camera.");
  connected = true;
}

// Sends a POST request to trigger the shutter
void CCAPI::triggerShutter() {
  char endpointUrl[128];
  snprintf(endpointUrl, sizeof(endpointUrl),
           "%s/ver100/shooting/control/shutterbutton", apiUrl);

  if (request("POST", endpointUrl, "{\"af\": false}") != HTTP_CODE_OK)
    return;

  snprintf(statusMsg, sizeof(statusMsg), "Successfully triggered shutter.");
}

// Sends a POST request to simulate pressing and holding the shutter
void CCAPI::pressShutter() {
  char endpointUrl[128];
  snprintf(endpointUrl, sizeof(endpointUrl),
           "%s/ver100/shooting/control/shutterbutton/manual", apiUrl);

  if (request("POST", endpointUrl,
              "{\"action\":\"full_press\",\"af\": false}") != HTTP_CODE_OK)
    return;

  snprintf(statusMsg, sizeof(statusMsg), "Successfully pressed shutter.");
  shutterIsPressed = true;
}

// Sends a POST request to simulate releasing the shutter
void CCAPI::releaseShutter() {
  char endpointUrl[128];
  snprintf(endpointUrl, sizeof(endpointUrl),
           "%s/ver100/shooting/control/shutterbutton/manual", apiUrl);

  if (request("POST", endpointUrl, "{\"action\":\"release\",\"af\": false}") !=
      HTTP_CODE_OK)
    return;

  snprintf(statusMsg, sizeof(statusMsg), "Successfully released shutter.");
  shutterIsPressed = false;
}

// Sends an arbitrary CCAPI request as part of a sequence
void CCAPI::executeAction(String name,
                          String method,
                          String url,
                          JsonVariantConst body) {
  char endpointUrl[128];
  snprintf(endpointUrl, sizeof(endpointUrl), "%s%s", apiUrl, url.c_str());

  String bodyString;
  serializeJson(body, bodyString);

  if (request(method.c_str(), endpointUrl, bodyString.c_str()) != HTTP_CODE_OK)
    return;

  snprintf(statusMsg, sizeof(statusMsg), "Successfully executed '%s' action.",
           name.c_str());

  // Keep track of manual shutter control
  if (url.endsWith("/shutterbutton/manual"))
    shutterIsPressed = body["action"] == "full_press";
}