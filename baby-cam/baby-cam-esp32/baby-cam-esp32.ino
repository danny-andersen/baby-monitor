#include <Arduino.h>
#include <WiFi.h>
#include <WiFiAP.h>
#include <WiFiMulti.h>

#include <WebServer.h>
#include <ArduinoJson.h>
#include <NimBLEDevice.h>
#include <NimBLEExtAdvertising.h>
#include <vector>

#include "wifi-defs.h"
#include "baby-cam-defs.h"
#include "wifi_creds.h"
#include "bluetooth.h"
#include "serial_comms.h"
#include "wifiStatus.h"
#include "audio.h"
#include "batt_volt_sense.h"
#include "infra_red_driver.h"


// -------------------------
// Setup
// -------------------------
void setup()
{
    delay(1000);
    D_SerialBegin(115200);
    unsigned long start = millis();
    while (!D_Serial && (millis() - start) < 3000) {
     vTaskDelay(pdMS_TO_TICKS(10));
    }
    D_println("Setup start");

    // preferences.begin("wifi-config", false); // Open in read-write mode (false)
    // preferences.clear();               // Delete all keys/values in "my-app"
    // preferences.end();          

    power_setup();
    setupInfraDriver();

    setupWifi();
    // setupStatusWebServer();
    setupI2S();
    setupAudioServer();
    startBLE();
    setupPiSerialComms();
    D_println("Set up complete");
}

// -------------------------
// Main loop
// -------------------------
void loop()
{
    //Check wifi still connected or can now connect 
    check_wifi();
    // Check on power situation
    power_control();
    driveInfraLight();
    //Handle AP or Status client
    server.handleClient();
    requestPiStatus();  //Send regular status check to PI
    if (video_power && pi_last_req_time > 0) {
        checkPiResponse();  //Check for any comms from PI
        if (request_pi_addr) {
            requestPiAddr();
        }
        if (video_ap != audio_ap) {
            //The PI has connected to a different wifi network - force it to change
            requestPISetAP();
        }
    }
    checkBLE();
    vTaskDelay(pdMS_TO_TICKS(10));
    // D_printf("Batttery perc: %f\n", batt_percentage);
    // delay(1000);
}