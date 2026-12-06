
void setupWebServer() {
    
    server.on("/", HTTP_GET, handleStatusRoot);
    server.on("/video", HTTP_GET, handleVideoRequest);
    server.on("/status", HTTP_GET, handleStatusRoot);
    server.on("/addFromForm", HTTP_POST, handleAddFromForm);
    server.on("/wifi/list", HTTP_GET, handleWifiList);
    server.on("/wifi/scan", HTTP_GET, handleWifiScan);
    server.on("/wifi/add", HTTP_POST, handleWifiAdd);
    server.on("/wifi/delete", HTTP_POST, handleWifiDelete);
    server.onNotFound(handleStatusRoot);

    server.begin();

    D_println("HTTP server started");

}

// Catch disconnect events to detect authentication failures
void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    uint8_t reason = info.wifi_sta_disconnected.reason;
    
    // Common wrong-password / handshake failure codes on ESP32:
    // 2   = WIFI_REASON_AUTH_EXPIRE
    // 15  = WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT
    // 202 = WIFI_REASON_AUTH_FAIL
    // 203 = WIFI_REASON_ASSOC_FAIL
    // 204 = WIFI_REASON_HANDSHAKE_TIMEOUT
    if (reason == WIFI_REASON_AUTH_FAIL || 
        reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || 
        reason == WIFI_REASON_HANDSHAKE_TIMEOUT ||
        reason == WIFI_REASON_AUTH_EXPIRE) {
      authFailedFlag = reason;
    }
  }
}

int8_t getBestWiFi(unsigned long timeoutPerNetworkMs = WIFI_TIMEOUT_MS) {
  if (WiFi.status() == WL_CONNECTED) return true;

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);

  int foundCount = WiFi.scanNetworks();
  if (foundCount <= 0) return false;

  int8_t bestIndex = -1;
  int bestRSSI = -1000;

  // Match scanned networks against non-blacklisted known networks
  for (int i = 0; i < foundCount; i++) {
    String scannedSSID = WiFi.SSID(i);
    int rssi = WiFi.RSSI(i);

    for (int j = 0; j < networkCount; j++) {
      if (networkList[j].goodNetwork && scannedSSID == networkList[j].ssid) {
        if (rssi > bestRSSI) {
          bestRSSI = rssi;
          bestIndex = j;
        }
      }
    }
  }

  //Clear bad flag on networks that are not present - they may have failed if the network went down
  for (uint8_t i = 0; i < networkCount; i++) {
    if (!networkList[i].goodNetwork) {
      bool found = false;
      for (int j = 0; j < foundCount; j++)
      {
          String ssid = WiFi.SSID(j);
          if (ssid.compareTo(networkList[i].ssid) == 0) {
            found = true;
            break;
          }
      }
      if (!found) {
        networkList[i].goodNetwork = true;
      }
    }
  }
  WiFi.scanDelete(); // Free scan memory
  if (bestIndex == -1) {
    Serial.println("No valid (non-blacklisted) known networks in range.");
  }
  return bestIndex;
}

void tryKnownNetwork(int networkId)
{
  const char *ssid = networkList[networkId].ssid;
  const char *password = networkList[networkId].password;
  // D_printf("Attempting connection to %s (id=%d) password %s\n", ssid, networkId, password);
  D_printf("Attempting connection to wifi %s\n", ssid);
  wifiState = WIFI_CONNECTING;
  connectStartTime = millis();
  if (configAPActive) {
    // Keep AP running, but use both AP and station mode
    WiFi.mode(WIFI_AP_STA);
  } else {
    // Start in station mode
    WiFi.mode(WIFI_STA);
  }
  //Catch auth fail events to blacklist networks
  WiFi.onEvent(onWiFiEvent);
  // Disable ESP32's built-in background auto-reconnect so it doesn't fight our logic
  WiFi.setAutoReconnect(false); 
  // Disable any power saving
  WiFi.setSleep(false);
  authFailedFlag = 0;
  WiFi.begin(ssid, password);
}

bool connectToBestWifi() {
  if (wifiState == WIFI_CONNECTING) {
    //Already connecting
    return true;
  }
  connectingNetwork = getBestWiFi();
  if (connectingNetwork != -1) {
    tryKnownNetwork(connectingNetwork);
    return true;
  }
  //No known networks found to try
  D_println("Found no known good Wifi networks");
  wifiState = WIFI_DISCONNECTED;;
  return false;
}

void blacklistNetwork(int8_t i) {
    if (i != -1) {
      D_printf("Marking network %s as bad\n", networkList[i].ssid);
      networkList[i].goodNetwork = false;
    }
}

void monitorWifiConnection()
{
    if (WiFi.status() == WL_CONNECTED)
    {
        D_printf("Connected to %s\n",
                      WiFi.SSID().c_str());

        D_printf("IP address: %s\n",
                      WiFi.localIP().toString().c_str());

        connectingNetwork = -1;
        if (configAPActive) {
          // Stop configuration AP after successful connection
          server.close();
          server.stop();
          WiFi.softAPdisconnect(true);
          configAPActive = false;
          D_println("SoftAP stopped");
        }
        //Update BLE chara
        notifyIPChange();
        audio_ip = WiFi.localIP().toString();
        audio_ap = WiFi.SSID();
        D_printf("\nWifi connected to network: IP address: %s, on AP: %s\n", audio_ip, audio_ap);
        setupWebServer();
        wifiState = WIFI_CONNECTED;
    } else if (authFailedFlag > 0 || millis() - connectStartTime > WIFI_TIMEOUT_MS) {
        if (authFailedFlag > 0) {
          D_printf("Got an authentication failure %d for %s (id=%d) - ",authFailedFlag,networkList[connectingNetwork].ssid, connectingNetwork);
        blacklistNetwork(connectingNetwork);
        } else {
          D_printf("Timed out connecting to %s (id=%d)", networkList[connectingNetwork].ssid, connectingNetwork);
        }
        // Stop the failed station connection
        WiFi.disconnect(false, false);
        // Remain in AP+STA mode
        connectingNetwork = -1;
        if (configAPActive) {
          if (wifiState != WIFI_RETRY) {
            wifiState = WIFI_AP_MODE;
          }
        } else {
          wifiState = WIFI_DISCONNECTED;
        }
    }
}

// ============================================================
// START CONFIGURATION ACCESS POINT
// ============================================================

void startConfigAP()
{
    if (configAPActive)
        return;

    D_println();
    D_println("Starting WiFi configuration AP");

    WiFi.mode(WIFI_AP_STA);

    WiFi.softAPConfig(
        AP_IP,
        AP_GATEWAY,
        AP_SUBNET);

    if (!WiFi.softAP(AP_SSID, AP_PASSWORD))
    {
        D_println("SoftAP startup failed");
        return;
    }

    setupWebServer();

    configAPActive = true;
    wifiState = WIFI_AP_MODE;

    D_println("Configuration AP started");

    D_print("SSID: ");
    D_println(AP_SSID);

    D_print("IP: ");
    D_println(WiFi.softAPIP());
    //Update time last wifi was checked - client is connected
    lastWifiCheckMillis = millis();
    bleClientHasConnected = false;
}

void setupWifi() {
    // Load saved networks
    loadNetworks();
    //Merge in preconfigured (only done once)
    mergePreconfiguredNetworks();

    D_print("Loaded networks: ");
    for (uint8_t i=0; i<networkCount; i++) {
        D_print(networkList[i].ssid);
        D_print(", ");
    }
    D_println();

    // Connect to Wifi
    D_println("Waiting for wifi");
    do  {
      if (!connectToBestWifi()) {
        //No good networks in range
        break;
      }
      monitorWifiConnection();
      vTaskDelay(pdMS_TO_TICKS(100));
    } while (wifiState == WIFI_CONNECTING);
    if (wifiState == WIFI_DISCONNECTED)
    {
      // No known found - start configuration portal
      startConfigAP();
    }
}

void check_wifi() {
    if (wifiState == WIFI_CONNECTING) {
      monitorWifiConnection();
    } else if (millis() - lastWifiCheckMillis > WIFI_CHECK_INTERVAL) {
      D_printf("Heap=%u, Min Heap=%u RSSI=%d dBm \n", ESP.getFreeHeap(), ESP.getMinFreeHeap(), WiFi.RSSI());
      lastWifiCheckMillis = millis();
      if (WiFi.status() != WL_CONNECTED) {
          if (wifiState == WIFI_CONNECTED) {
            //Lost connection
            D_println("Lost wifi");
            server.close();
            server.stop();
          }
          if (!configAPActive) {
            // In normal wifi client mode and we have lost connection - try connecting again
            wifiState = WIFI_DISCONNECTED;
            if (!connectToBestWifi()) {
              //No known good SSIDs - go into ConfigAP mode
              startConfigAP();
              return;
            }
          } else {
            if (wifiState == WIFI_RETRY) {
              //This is set if a new Wifi AP has been added
              //Try connecting
              if (!connectToBestWifi()) {
                wifiState = WIFI_AP_MODE;
              }
            } else {
              //In config AP mode its not safe doing a wifi scan
              // int noOfClients = WiFi.softAPgetStationNum();
              // if (noOfClients > 0) {
              //   D_printf("in AP mode - with %d clients - not checking WIFI\n");
              //   return;
              // } else if (!bleClientHasConnected) {
              //   //No bluetooth clients have connected so safeish to do a wifi scan to see if a known network is now in range
              //   D_printf("In AP mode - doing a wifi scan\n");
              //   if (!connectToBestWifi()) {
              //     wifiState = WIFI_AP_MODE;
              //   }
              // }
            }
          }
      } 
    }
}