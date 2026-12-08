
#include "WiFiStation.h"

#include "esp_log.h"
#include "esp_err.h"
#include "lwip/ip4_addr.h"

#include <cstring>
#include <cstdio>

// Logging tag used to identify this class's messages.
static const char* TAG = "WiFiStation";



/**
 * @brief
 * @todo doesn't recognize failure to connect to router 
 */


// --------------------------------------------------
// CONSTRUCTOR
// --------------------------------------------------

WiFiStation::WiFiStation(
    const char* ssid,
    const char* password
)
    : ssid_(ssid),
      password_(password),
      ipAddress_("") {

    // We are only storing the pointers to the
    // credentials, not copying the strings.
    //
    // Therefore, the strings passed to the
    // constructor must remain valid.
}


// --------------------------------------------------
// START WI-FI
// --------------------------------------------------

bool WiFiStation::start() {

    // 1. Create a FreeRTOS event group.
    //
    // We will set WIFI_CONNECTED_BIT when the
    // ESP32 successfully obtains an IP address.
    wifiEventGroup_ = xEventGroupCreate();

    if (wifiEventGroup_ == nullptr) {
        ESP_LOGE(TAG, "Failed to create event group");
        return false;
    }

    // 2. Initialize the TCP/IP network stack.
    //
    // This enables the ESP32 to use IP networking.
    ESP_ERROR_CHECK(esp_netif_init());

    // 3. Create ESP-IDF's default event loop.
    //
    // The event loop distributes Wi-Fi and IP
    // events to registered callback functions.
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // 4. Create the default Wi-Fi station interface.
    //
    // This integrates the Wi-Fi driver with the
    // TCP/IP stack and its DHCP client.
    esp_netif_create_default_wifi_sta();

    // 5. Create a Wi-Fi configuration structure
    // with Espressif's recommended defaults.
    wifi_init_config_t initConfig =
        WIFI_INIT_CONFIG_DEFAULT();

    // Initialize the Wi-Fi driver.
    ESP_ERROR_CHECK(esp_wifi_init(&initConfig));

    // 6. Register our callback for Wi-Fi events.
    //
    // WIFI_EVENT + ESP_EVENT_ANY_ID means we
    // receive all events in the WIFI_EVENT family.
    //
    // "this" points to our WiFiStation instance.
    // We will recover it inside the static callback.
    ESP_ERROR_CHECK(esp_event_handler_register(
        WIFI_EVENT,
        ESP_EVENT_ANY_ID,
        &WiFiStation::wifiEventHandler,
        this
    ));

    // 7. Register the same callback for the event
    // that indicates DHCP has supplied an IP.
    ESP_ERROR_CHECK(esp_event_handler_register(
        IP_EVENT,
        IP_EVENT_STA_GOT_IP,
        &WiFiStation::wifiEventHandler,
        this
    ));

    // 8. Configure the router credentials.
    //
    // Initialize all configuration fields to zero.
    wifi_config_t wifiConfig = {};

    // Copy the SSID into ESP-IDF's fixed-size array.
    //
    // The -1 leaves room for the null terminator.
    snprintf(
        reinterpret_cast<char*>(wifiConfig.sta.ssid),
        sizeof(wifiConfig.sta.ssid),
        "%s",
        ssid_
    );

    // Copy the Wi-Fi password.
    snprintf(
        reinterpret_cast<char*>(wifiConfig.sta.password),
        sizeof(wifiConfig.sta.password),
        "%s",
        password_
    );

    wifiConfig.sta.threshold.authmode = WIFI_AUTH_WPA_WPA2_PSK;
    // 9. Set Wi-Fi mode to station.
    //
    // WIFI_MODE_STA:
    // Connect to an existing router.
    //
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    // WIFI_MODE_AP:
    // ESP32 creates its own access point.

    // 10. Apply the Wi-Fi settings.
    ESP_ERROR_CHECK(esp_wifi_set_config(
        WIFI_IF_STA,
        &wifiConfig
    ));

    // 11. Start the Wi-Fi driver.
    //
    // This does NOT mean we are connected yet.
    //
    // Starting the driver generates the
    // WIFI_EVENT_STA_START event.
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Wi-Fi driver started");

    // Connection continues asynchronously.
    return true;
}


// --------------------------------------------------
// WI-FI EVENT HANDLER
// --------------------------------------------------

void WiFiStation::wifiEventHandler(
    void* arg,
    esp_event_base_t eventBase,
    int32_t eventId,
    void* eventData
) {

    // ESP-IDF calls this static function.
    //
    // Recover our actual C++ object using the
    // pointer originally passed during registration.
    auto* self = static_cast<WiFiStation*>(arg);

    // ----------------------------------------------
    // EVENT 1: WI-FI DRIVER STARTED
    // ----------------------------------------------
    if (eventBase == WIFI_EVENT &&
        eventId == WIFI_EVENT_STA_START) {

        ESP_LOGI(TAG, "Connecting to router...");

        // Begin authentication and association
        // with the configured Wi-Fi network.
        esp_wifi_connect();
    }

    // ----------------------------------------------
    // EVENT 2: WI-FI DISCONNECTED
    // ----------------------------------------------
    else if (eventBase == WIFI_EVENT &&
             eventId == WIFI_EVENT_STA_DISCONNECTED) {

        ESP_LOGW(TAG, "Wi-Fi disconnected");

        // Clear the connected bit because the
        // station no longer has a usable connection.
        xEventGroupClearBits(
            self->wifiEventGroup_,
            WIFI_CONNECTED_BIT
        );

        // The old IP address is no longer considered
        // valid by our application.
        self->ipAddress_.clear();

        // Attempt another Wi-Fi connection.
        //
        // For simplicity, this starter retries
        // indefinitely.
        ESP_ERROR_CHECK(esp_wifi_connect());
    }

    // ----------------------------------------------
    // EVENT 3: DHCP ASSIGNED AN IP ADDRESS
    // ----------------------------------------------
    else if (eventBase == IP_EVENT &&
             eventId == IP_EVENT_STA_GOT_IP) {

        // eventData points to the information
        // associated with this particular IP event.
        auto* event =
            static_cast<ip_event_got_ip_t*>(eventData);

        // IPv4 addresses require at most 15 visible
        // characters, plus one null terminator.
        char ipBuffer[16];

        // IPSTR is the format string "%d.%d.%d.%d".
        //
        // IP2STR extracts the four octets from
        // the IP address structure.
        snprintf(
            ipBuffer,
            sizeof(ipBuffer),
            IPSTR,
            IP2STR(&event->ip_info.ip)
        );

        ESP_LOGI(TAG, "Buffer IP: '%s'", ipBuffer);
        // Store the address in our class.
        self->ipAddress_ = ipBuffer;

        ESP_LOGI(
            TAG,
            "Connected! Local IP: %s",
            self->ipAddress_.c_str()
        );

        // Signal that networking is ready.
        //
        // Any task waiting on this bit can now
        // continue its execution.
        xEventGroupSetBits(
            self->wifiEventGroup_,
            WIFI_CONNECTED_BIT
        );
    }
}


// --------------------------------------------------
// CHECK CONNECTION STATUS
// --------------------------------------------------
// @todo add ip adress bits
bool WiFiStation::isConnected() const {

    // The event group might not exist yet.
    if (wifiEventGroup_ == nullptr) {
        return false;
    }

    // Read the event group's current bits.
    EventBits_t bits =
        xEventGroupGetBits(wifiEventGroup_);

    // Bitwise AND checks whether the connected
    // bit is currently set.
    return (bits & WIFI_CONNECTED_BIT) != 0;
}


// --------------------------------------------------
// RETURN LOCAL IP ADDRESS
// --------------------------------------------------

std::string WiFiStation::getIPAddress() const {

    // Return a copy of the stored string.
    return ipAddress_;
}
