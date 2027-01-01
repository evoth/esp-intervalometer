#include "network.h"
#include <algorithm>
#include <vector>
#include "clock.h"
#include "platform.h"
#include "status.h"
#if defined(ESP32)
#include <ESPmDNS.h>
#include <mdns.h>
#else
#include <ESP8266mDNS.h>
#endif

static const char* WIFI_PATH = "/wifi.json";
static const char* AP_PASSWORD = "defgecd7";
static const unsigned long CONNECT_TIMEOUT = 20000;
static const unsigned long SCAN_TIMEOUT = 30000;
static const unsigned long RETRY_INTERVAL = 5 * 60 * 1000;
static const size_t MAX_NETWORKS = 20;

// Used for the address, e.g. http://esp-intervalometer.local
static const char* HOSTNAME = "esp-intervalometer";
static String hostname = HOSTNAME;

// Last 3 bytes of the MAC address, to differentiate multiple devices
static String macSuffix() {
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  return mac.substring(6);
}

void Network::begin() {
  // We save credentials ourselves, and decide when to reconnect
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_AP);

  String apSSID = BOARD_NAME "_AP_" + macSuffix();
  Serial.print("Starting soft-AP... ");
  Serial.println(WiFi.softAP(apSSID.c_str(), AP_PASSWORD) ? apSSID : "failed!");
  Serial.print("Soft-AP IP address: ");
  Serial.println(WiFi.softAPIP());

  if (loadSaved())
    connect();
}

bool Network::loadSaved() {
  JsonDocument doc;
  isSaved = storage.read(WIFI_PATH, doc) && doc["ssid"].is<const char*>();
  ssid = isSaved ? doc["ssid"].as<String>() : String();
  password = isSaved ? doc["password"].as<String>() : String();
  return isSaved;
}

void Network::connect() {
  state = Connecting;
  retryNow = false;
  attemptTime = millis();
  WiFi.mode(WIFI_AP_STA);
  WiFi.disconnect();
  WiFi.begin(ssid.c_str(), password.length() > 0 ? password.c_str() : nullptr);
  onChange();
}

void Network::fail(const String& message) {
  // Only replace the last status message if the user is waiting for this
  if (!isSaved) {
    statusCode = 500;
    snprintf(statusMsg, sizeof(statusMsg), "%s", message.c_str());
  }
  state = Failed;
  error = message;
  attemptTime = millis();
  // Stops searching
  WiFi.disconnect();
  WiFi.mode(WIFI_AP);
  onChange();
}

void Network::loop(bool isBusy) {
#if defined(ESP8266)
  if (state == Connected)
    MDNS.update();
#endif

  if (isScanning) {
    int count = WiFi.scanComplete();
    // Searching takes longer while hosting a network. The ESP32 library reports
    // that it failed after 6 seconds, but still finishes later.
    if (count >= 0 || millis() - scanTime > SCAN_TIMEOUT)
      finishScan(count);
    return;
  }

  switch (state) {
    case Connecting: {
      wl_status_t status = WiFi.status();
      if (status == WL_CONNECTED) {
        finishConnecting();
      } else if (millis() - attemptTime > CONNECT_TIMEOUT) {
        bool retrySaved = !isSaved;
        fail(status == WL_NO_SSID_AVAIL
                 ? "Could not find '" + ssid + "'."
                 : "Could not join '" + ssid +
                       "'. Check the password and signal.");
        // Go back to the network that worked before, if any
        if (retrySaved)
          retryNow = loadSaved();
      }
    } break;
    case Connected:
      if (WiFi.status() != WL_CONNECTED) {
        fail("Lost connection to '" + ssid + "'.");
        retryNow = true;
      }
      break;
    case Failed:
      if (isSaved && !isBusy &&
          (retryNow || millis() - attemptTime > RETRY_INTERVAL))
        connect();
      break;
    case Off:
      break;
  }
}

void Network::finishConnecting() {
  // Addresses would be ambiguous if both networks used the same range
  uint32_t mask = WiFi.subnetMask();
  if (((uint32_t)WiFi.localIP() & mask) == ((uint32_t)WiFi.softAPIP() & mask)) {
    fail("'" + ssid + "' can't be used, since it has the same range of IP "
         "addresses as the ESP's own network (192.168.4.x).");
    if (!isSaved)
      retryNow = loadSaved();
    return;
  }

  state = Connected;
  networks.clear();
  error = "";
  if (!isSaved) {
    statusCode = 200;
    snprintf(statusMsg, sizeof(statusMsg), "Joined '%s'.", ssid.c_str());
    JsonDocument doc;
    doc["ssid"] = ssid;
    doc["password"] = password;
    isSaved = storage.write(WIFI_PATH, doc);
    if (!isSaved)
      error = "Could not save the network, so it won't be joined after a restart.";
  }
  startMDNS();
  startClockSync();
  onChange();
}

// Makes the page available at a .local address. If another board on the network
// already uses it, add part of the MAC address.
void Network::startMDNS() {
  String fallback = String(HOSTNAME) + "-" + macSuffix();
  fallback.toLowerCase();
#if defined(ESP32)
  MDNS.end();
  hostname = fallback;
  if (!MDNS.begin(fallback.c_str()))
    return;
  if (MDNS.queryHost(HOSTNAME, 1000) == IPAddress() &&
      mdns_hostname_set(HOSTNAME) == ESP_OK)
    hostname = HOSTNAME;
#else
  MDNS.end();
  hostname = HOSTNAME;
  MDNS.setHostProbeResultCallback(
      [this, fallback](const char* name, bool isAvailable) {
        if (!isAvailable && hostname != fallback) {
          hostname = fallback;
          MDNS.setHostname(fallback);
          onChange();
        }
      });
  MDNS.begin(HOSTNAME);
#endif
  MDNS.addService("http", "tcp", 80);
}

void Network::scan(bool isBusy) {
  if (isBusy || state == Connecting) {
    statusCode = 409;
    snprintf(statusMsg, sizeof(statusMsg),
             isBusy ? "Stop the sequence before searching for networks."
                    : "Wait until joining the network is done.");
    return;
  }
  statusCode = 0;
  snprintf(statusMsg, sizeof(statusMsg), "Searching for networks...");
  if (isScanning)
    return;
  networks.clear();
  WiFi.mode(WIFI_AP_STA);
  isScanning = true;
  scanTime = millis();
  if (WiFi.scanNetworks(true) == WIFI_SCAN_FAILED)
    finishScan(WIFI_SCAN_FAILED);
  else
    onChange();
}

void Network::finishScan(int count) {
  isScanning = false;

  std::vector<int> order;
  for (int i = 0; i < count; i++)
    order.push_back(i);
  std::sort(order.begin(), order.end(),
            [](int a, int b) { return WiFi.RSSI(a) > WiFi.RSSI(b); });

  // Networks with multiple access points are listed once for each
  JsonArray list = networks.to<JsonArray>();
  for (int i : order) {
    String name = WiFi.SSID(i);
    bool isListed = name.length() == 0;
    for (JsonVariant item : list)
      isListed |= item["ssid"] == name;
    if (isListed || list.size() >= MAX_NETWORKS)
      continue;
    JsonObject item = list.add<JsonObject>();
    item["ssid"] = name;
    item["rssi"] = WiFi.RSSI(i);
  }
  WiFi.scanDelete();
  if (state != Connected)
    WiFi.mode(WIFI_AP);

  statusCode = count < 0 ? 500 : 200;
  snprintf(statusMsg, sizeof(statusMsg),
           count < 0 ? "Could not search for networks."
                     : "Finished searching for networks.");
  onChange();
}

void Network::join(const String& newSSID,
                   const String& newPassword,
                   bool isBusy) {
  bool isValid = newSSID.length() > 0 && newSSID.length() <= 32 &&
                 (newPassword.length() == 0 || newPassword.length() >= 8) &&
                 newPassword.length() <= 64;
  if (!isValid || isBusy || isScanning) {
    statusCode = isValid ? 409 : 400;
    snprintf(statusMsg, sizeof(statusMsg),
             !isValid ? "Network needs a name and a password of at least 8 "
                        "characters (or none if it's open)."
             : isBusy ? "Stop the sequence before joining a network."
                      : "Wait until searching for networks is done.");
    return;
  }
  ssid = newSSID;
  password = newPassword;
  isSaved = false;
  error = "";
  statusCode = 0;
  snprintf(statusMsg, sizeof(statusMsg), "Joining '%s'...", ssid.c_str());
  connect();
}

void Network::forget() {
  storage.remove(WIFI_PATH);
  state = Off;
  error = "";
  ssid = "";
  password = "";
  isSaved = false;
  MDNS.end();
  WiFi.disconnect();
  WiFi.mode(WIFI_AP);
  statusCode = 200;
  snprintf(statusMsg, sizeof(statusMsg), "Forgot Wi-Fi network.");
  onChange();
}

void Network::describe(JsonDocument& doc) {
  static const char* STATES[] = {"off", "connecting", "connected", "failed"};
  doc["state"] = STATES[state];
  doc["error"] = error;
  doc["ssid"] = ssid;
  doc["isSaved"] = isSaved;
  doc["isScanning"] = isScanning;
  doc["networks"] = networks;
  if (state == Connected) {
    doc["ip"] = WiFi.localIP().toString();
    doc["hostname"] = hostname + ".local";
  }
}
