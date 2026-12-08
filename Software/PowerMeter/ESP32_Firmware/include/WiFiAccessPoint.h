
#pragma once

// ESP-IDF networking functions
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"

// FreeRTOS event groups let one task wait for
// another task or event handler to signal something.
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

// Standard C++ string for storing our IP address.
#include <string>

class WiFiAccessPoint {
public:

    // Constructor.
    // We give the object the SSID and password
    // of the soft ap
    WiFiAccessPoint(const char* ssid, const char* password);

    // Initialize Wi-Fi and begin connecting.
    // Returns true if initialization succeeds.
    // The actual connection is asynchronous.
    bool start();

    // Check whether we have received an IP address.
    bool isConnected();

    // Get connected deivices Ip adress
    std::string getIPAddress();

private:

    // Router credentials.
    const char* ssid_;
    const char* password_;

    // FreeRTOS event group used for connection status.
    EventGroupHandle_t wifiEventGroup_ = nullptr;

    // BIT0 represents "Wi-Fi connected and IP obtained".
    static constexpr EventBits_t WIFI_CONNECTED_BIT = BIT0;
    static constexpr EventBits_t WIFI_FAIL_BIT = BIT1;
    static constexpr EventBits_t IP_RECEIVED_BIT = BIT2;

    // Store the connected device's IP address.
    std::string ipAddress_;
    uint8_t macAddress_ [6];
    std::string hostName_;

    // A static callback is necessary because ESP-IDF
    // expects a C-style function pointer.
    //
    // arg is used to recover the WiFiStation object.
    static void wifiEventHandler(
        void* arg,
        esp_event_base_t eventBase,
        int32_t eventId,
        void* eventData
    );
};
