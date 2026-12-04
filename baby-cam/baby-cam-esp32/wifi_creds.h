#include <set>
#include <Preferences.h>

#ifndef BLE_DEF
#include "bluetooth.h"
#endif

Preferences preferences;

// ============================================================
// CREDENTIAL STORAGE
// ============================================================

void saveNetworks()
{

    preferences.begin("wifi-config", false);

    preferences.putUChar("count",
                         (uint8_t)networks.size());

    for (size_t i = 0; i < networks.size(); i++)
    {

        String ssidKey = "ssid" + String(i);
        String passKey = "pass" + String(i);

        preferences.putString(
            ssidKey.c_str(),
            networks[i].ssid);

        preferences.putString(
            passKey.c_str(),
            networks[i].password);
    }

    preferences.end();
}

// Add or update a network

bool addNetwork(const String &ssid,
                const String &password)
{

    if (ssid.length() == 0 || ssid.length() > 32)
        return false;

    if (password.length() > 63)
        return false;

    uint8_t cnt = 0;
    for (auto &network : networks)
    {

        if (network.ssid == ssid)
        {

            network.password = password;
            strncpy(networkList[cnt].password, password.c_str(), sizeof(password));

            wifiMulti.addAP(
                ssid.c_str(),
                password.c_str());

            saveNetworks();

            return true;
        }
        cnt++;
    }

    if (networks.size() >= MAX_NETWORKS)
        return false;

    WiFiCredential credential;

    credential.ssid = ssid;
    credential.password = password;

    strncpy(networkList[networkCount].ssid, credential.ssid.c_str(), sizeof(credential.ssid));
    strncpy(networkList[networkCount].password, credential.password.c_str(), sizeof(credential.password));
    networkList[networkCount].goodNetwork = true;

    networks.push_back(credential);
    networkCount += 1; 

    wifiMulti.addAP(
        ssid.c_str(),
        password.c_str());

    saveNetworks();

    return true;
}

void mergePreconfiguredNetworks() {

    bool changed = false;

    for (size_t i = 0; i < PRECONFIGURED_WIFI_COUNT; i++) {

        String ssid = PRECONFIGURED_WIFI[i].ssid;
        String password = PRECONFIGURED_WIFI[i].password;

        bool found = false;
        for (const auto& network : networks) {

            if (network.ssid == ssid) {
                found = true;
                if (password != network.password) {
                    //Password has been changed - re-add
                    D_printf("Changing password for AP %s\n", ssid);
                    if (!addNetwork(ssid, password)) {
                        D_println("Failed to change password");
                    }
                }
                break;
            }
        }

        if (!found) {

            if (networks.size() >= MAX_NETWORKS) {
                D_println("Maximum WiFi networks reached");
                break;
            }

            WiFiCredential credential;

            credential.ssid = ssid;
            credential.password = password;

            strncpy(networkList[networkCount].ssid, credential.ssid.c_str(), sizeof(credential.ssid));
            strncpy(networkList[networkCount].password, credential.password.c_str(), sizeof(credential.password));
            networkList[networkCount].goodNetwork = true;

            networks.push_back(credential);
            networkCount++;

            D_println("Added predefined WiFi: " + ssid);

            changed = true;
        }
    }

    if (changed) {
        saveNetworks();
    }

    // Rebuild WiFiMulti list from the complete network list

    wifiMulti.APlistClean();

    for (const auto& network : networks) {

        wifiMulti.addAP(
            network.ssid.c_str(),
            network.password.c_str()
        );
    }

    D_printf("Total configured WiFi networks: %d\n",
                  networks.size());
}

void loadNetworks()
{

    networks.clear();
    networkCount = 0;

    preferences.begin("wifi-config", true);

    uint8_t count = preferences.getUChar("count", 0);

    if (count > MAX_NETWORKS)
        count = MAX_NETWORKS;

    networkCount = count;
    for (uint8_t i = 0; i < count; i++)
    {

        String ssidKey = "ssid" + String(i);
        String passKey = "pass" + String(i);

        String ssid = preferences.getString(
            ssidKey.c_str(), "");

        String password = preferences.getString(
            passKey.c_str(), "");

        if (ssid.length() > 0)
        {

            WiFiCredential credential;

            credential.ssid = ssid;
            credential.password = password;

            strncpy(networkList[i].ssid, credential.ssid.c_str(), sizeof(credential.ssid));
            strncpy(networkList[i].password, credential.password.c_str(), sizeof(credential.password));
            networkList[i].goodNetwork = true;
            networks.push_back(credential);

            wifiMulti.addAP(
                ssid.c_str(),
                password.c_str());

            D_printf("Loaded WiFi: %s and saved %d as %s\n", ssid, i, networkList[i].ssid);
        }
    }

    preferences.end();

    D_printf("Loaded %d WiFi networks\n",
                  networks.size());
}

// ============================================================
// WIFI CONNECTION
// ============================================================

bool connectWiFi(uint32_t timeoutMs)
{

    D_println();
    D_println("Connecting to WiFi...");

    unsigned long startTime = millis();

    while (millis() - startTime < timeoutMs)
    {
        if (wifiMulti.run() == WL_CONNECTED)
        {
            D_println();
            D_println("WiFi connected");
            D_print("SSID: ");
            D_println(WiFi.SSID());
            D_print("IP: ");
            D_println(WiFi.localIP());
            return true;
        }
        delay(250);
    }
    D_println("WiFi connection timeout");
    return false;
}


// ============================================================
// SOFTAP CONFIGURATION WEB PAGE
// ============================================================

const char CONFIG_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESP32 WiFi Configuration</title>

<style>
body {
    font-family: Arial, sans-serif;
    background: #20252b;
    color: white;
    margin: 0;
    padding: 25px;
}
.container {
    max-width: 400px;
    margin: auto;
    background: #303840;
    padding: 22px;
    border-radius: 12px;
}
h2 {
    text-align: center;
}
input {
    box-sizing: border-box;
    width: 100%;
    padding: 12px;
    margin: 8px 0 18px;
    border-radius: 5px;
    border: 1px solid #777;
    font-size: 16px;
}
button {
    width: 100%;
    padding: 14px;
    background: #1686dc;
    border: none;
    border-radius: 5px;
    color: white;
    font-size: 17px;
}
.small {
    color: #bbb;
    font-size: 13px;
    text-align: center;
}
</style>
</head>

<body>

<div class="container">

<h2>WiFi Configuration</h2>

<p>Enter the credentials of your WiFi access point.</p>

<form action="/addFromForm" method="POST">

<label>Network name (SSID)</label>
<input type="text" name="ssid"
       maxlength="32" required>

<label>WiFi password</label>
<input type="password" name="password"
       maxlength="63">

<button type="submit">Save and Connect</button>

</form>

<p class="small">
ESP32-C6 WiFi provisioning
</p>

</div>

</body>
</html>
)rawliteral";

// ============================================================
// WEB SERVER HANDLERS
// ============================================================

void handleConfigRoot()
{
    D_println("AP Config root page");
    server.send_P(
        200,
        "text/html",
        CONFIG_PAGE);
}

void rebuildNetworkList()
{
    memset(
        networkList,
        0,
        sizeof(networkList));

    networkCount =
        min(
            networks.size(),
            (size_t)MAX_NETWORKS);

    for (size_t i = 0;
         i < networkCount;
         i++)
    {
        strncpy(
            networkList[i].ssid,
            networks[i].ssid.c_str(),
            sizeof(networkList[i].ssid) - 1);

        strncpy(
            networkList[i].password,
            networks[i].password.c_str(),
            sizeof(networkList[i].password) - 1);

        networkList[i].goodNetwork = true;
    }
}

void handleWifiList() {
    D_println("AP Config wifi list page");

    JsonDocument doc;

    JsonArray array =
        doc.to<JsonArray>();

    for (uint8_t i=0; i<networkCount; i++)
    {
        JsonObject obj =
            array.add<JsonObject>();

        obj["ssid"] = networkList[i].ssid;
    }

    String response;

    serializeJson(
        doc,
        response);

    server.send(
        200,
        "application/json",
        response);
}

void handleWifiScan() {
    D_println("Scanning WiFi...");

    // WiFi.mode(WIFI_AP_STA);
    int count = WiFi.scanNetworks(false, true);
    D_printf("Scan returned %d networks:", count);
    if (count < 0)
    {
        server.send(
            500,
            "application/json",
            "{\"error\":\"WiFi scan failed\"}");
        return;
    }        

    std::set<String> seen;
    JsonDocument doc;
    JsonArray array = doc.to<JsonArray>();

    for (int i = 0; i < count; i++)
    {
        String ssid = WiFi.SSID(i);
        //Check for dupes
        if (seen.count(ssid) || ssid == "") {
            continue;
        }
        seen.insert(ssid);
        JsonObject obj =
            array.add<JsonObject>();
        obj["ssid"] = ssid;
        D_print(" " + ssid);
        obj["rssi"] = WiFi.RSSI(i);
        int quality;
        if (WiFi.RSSI(i) > -55)
            quality = 100;
        else if (WiFi.RSSI(i) > -65)
            quality = 75;
        else if (WiFi.RSSI(i) > -75)
            quality = 50;
        else
            quality = 25;
        obj["quality"] = quality;

        obj["secure"] =
            WiFi.encryptionType(i) !=
            WIFI_AUTH_OPEN;
    }
    D_println();
    WiFi.scanDelete();

    String response;
    serializeJson(
        doc,
        response);

    D_print("Sending response: ");
    D_println(response);

    server.send(
        200,
        "application/json",
        response);
}

void handleWifiAdd() {
    D_println("Adding WiFi...");

    // 1. Check if the raw body exists
    if (!server.hasArg("plain")) {
        server.send(400, "application/json", "{\"error\":\"Body not received\"}");
        return;
    }

    // 2. Extract the raw JSON string
    String body = server.arg("plain");

    // 3. Parse the JSON (ArduinoJson v7 syntax)
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, body);

    if (error) {
        server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }

    // 4. Read values from the JSON object
    String ssid = doc["ssid"] | "";
    String password = doc["password"] | "";

    if (ssid.isEmpty())
    {
        server.send(
            400,
            "application/json",
            "{\"error\":\"SSID required\"}");

        return;
    }

    ssid.trim();

    if (ssid.length() == 0 ||
        ssid.length() > 32 ||
        password.length() > 63)
    {

        server.send(
            400,
            "text/plain",
            "Invalid credentials");

        return;
    }

    D_println();
    D_println("New WiFi credentials received");

    D_print("SSID: ");
    D_println(ssid);

    if (!addNetwork(ssid, password))
    {

        server.send(
            400,
            "text/plain",
            "Unable to store network");

        return;
    }
    if (configAPActive) {
        server.send(
            200,
            "text/html",
            "<html><body>"
            "<h2>Credentials saved</h2>"
            "<p>Attempting WiFi connection...</p>"
            "<p>You can close this page.</p>"
            "</body></html>");
        //Now try connecting to the new network
        delay(500);

        if (connectWiFi(NEW_WIFI_TIMEOUT_MS))
        {
            // Stop configuration AP after successful connection
            server.close();
            server.stop();
            WiFi.softAPdisconnect(true);
            D_println("Provisioning successful");
            configAPActive = false;
        }
        else
        {
            D_println("New network connection failed");
            // Keep the configuration AP running.
            // The user can enter different credentials.
        }
    } else {
        server.send(
            200,
            "application/json",
            "{\"result\":\"ok\"}");
    }
}

//Note this is only called if the web form is used rather than a REST post
void handleAddFromForm()
{
    D_println("AP Config save page");

    if (!server.hasArg("ssid") || !server.hasArg("password"))
    {
        server.send(
            400,
            "text/plain",
            "Missing SSID or password");
        return;
    }
    String ssid = server.arg("ssid");
    String password = server.arg("password");
    ssid.trim();

    if (ssid.length() == 0 || ssid.length() > 32 || password.length() > 63)
    {
        server.send(
            400,
            "text/plain",
            "Invalid credentials");
        return;
    }

    D_println();
    D_println("New WiFi credentials received");
    D_print("SSID: ");
    D_println(ssid);

    if (!addNetwork(ssid, password))
    {
        server.send(
            400,
            "text/plain",
            "Unable to store network");
        return;
    }
    if (configAPActive) {
        server.send(
            200,
            "text/html",
            "<html><body>"
            "<h2>Credentials saved</h2>"
            "<p>Attempting WiFi connection...</p>"
            "<p>You can close this page.</p>"
            "</body></html>");
        //Now try connecting to the new network
        delay(500);
        if (connectWiFi(NEW_WIFI_TIMEOUT_MS))
        {
            // Stop configuration AP after successful connection
            server.close();
            server.stop();
            WiFi.softAPdisconnect(true);
            D_println("Provisioning successful");
            configAPActive = false;
        }
        else
        {
            D_println("New network connection failed");
            // Keep the configuration AP running.
            // The user can enter different credentials.
        }
    } else {
        server.send(
            200,
            "application/json",
            "{\"result\":\"ok\"}");
    }

}

void handleWifiDelete() {
    D_println("Delete WiFi AP...");

    // 1. Check if the raw body exists
    if (!server.hasArg("plain")) {
        server.send(400, "application/json", "{\"error\":\"Body not received\"}");
        return;
    }

    // 2. Extract the raw JSON string
    String body = server.arg("plain");

    // 3. Parse the JSON (ArduinoJson v7 syntax)
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, body);

    if (error) {
        server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }
    String ssid =
        doc["ssid"] | "";

    if (ssid.isEmpty())
    {
        server.send(
            400,
            "application/json",
            "{\"error\":\"SSID required\"}");
        return;
    }

    bool removed = false;
    for (auto it = networks.begin(); it != networks.end(); ++it)
    {
        if (it->ssid == ssid)
        {
            networks.erase(it);
            removed = true;
            break;
        }
    }

    rebuildNetworkList();
    saveNetworks();

    JsonDocument response;
    response["removed"] = removed;

    response["count"] = networks.size();

    String json;

    serializeJson(
        response,
        json);

    server.send(
        200,
        "application/json",
        json);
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

    if (!WiFi.softAP(
            AP_SSID,
            AP_PASSWORD))
    {

        D_println("SoftAP startup failed");
        return;
    }

    server.on("/addFromForm", HTTP_POST, handleAddFromForm);
    server.on("/wifi/list", HTTP_GET, handleWifiList);
    server.on("/wifi/scan", HTTP_GET, handleWifiScan);
    server.on("/wifi/add", HTTP_POST, handleWifiAdd);
    server.on("/wifi/delete", HTTP_POST, handleWifiDelete);

    server.begin();

    configAPActive = true;

    D_println("Configuration AP started");

    D_print("SSID: ");
    D_println(AP_SSID);

    D_print("IP: ");
    D_println(WiFi.softAPIP());
}

