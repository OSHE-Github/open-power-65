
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

class WiFiStation {
public:

    // Constructor.
    // We give the object the SSID and password
    // of the router we want to join.
    WiFiStation(const char* ssid, const char* password);

    // Initialize Wi-Fi and begin connecting.
    // Returns true if initialization succeeds.
    // The actual connection is asynchronous.
    bool start();

    // Check whether we have received an IP address.
    bool isConnected() const;

    // Get the ESP32's local IPv4 address.
    std::string getIPAddress() const;

private:

    // Router credentials.
    const char* ssid_;
    const char* password_;

    // FreeRTOS event group used for connection status.
    EventGroupHandle_t wifiEventGroup_ = nullptr;

    // BIT0 represents "Wi-Fi connected and IP obtained".
    static constexpr EventBits_t WIFI_CONNECTED_BIT = BIT0;
    static constexpr EventBits_t WIFI_FAIL_BIT = BIT1;
    static constexpr EventBits_t IP_Received = BIT2;

    // Store the local IP address.
    std::string ipAddress_;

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
