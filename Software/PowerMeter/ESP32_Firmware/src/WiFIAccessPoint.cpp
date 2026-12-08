
#include "WiFiAccessPoint.h"

#include "esp_log.h"
#include "esp_err.h"
#include "lwip/ip4_addr.h"
#include "esp_mac.h"
#include <cstring>
#include <cstdio>

// Logging tag used to identify this class's messages.
static const char* TAG = "WiFiAccessPoint";

// --------------------------------------------------
// CONSTRUCTOR
// --------------------------------------------------

WiFiAccessPoint::WiFiAccessPoint(
    const char* ssid,
    const char* password
)
    : ssid_(ssid),
      password_(password),
      ipAddress_(""), 
      macAddress_(),
      hostName_("") {

    // We are only storing the pointers to the
    // credentials, not copying the strings.
    //
    // Therefore, the strings passed to the
    // constructor must remain valid.
}


// --------------------------------------------------
// START WI-FI
// --------------------------------------------------

bool WiFiAccessPoint::start() {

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
    esp_netif_create_default_wifi_ap();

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
        &WiFiAccessPoint::wifiEventHandler,
        this
    ));

    //particulary intersred in IP_EVEnt assigedned ip_to_client
    ESP_ERROR_CHECK(esp_event_handler_register(
        IP_EVENT,
        ESP_EVENT_ANY_ID,
        &WiFiAccessPoint::wifiEventHandler,
        this
    ));

    // 8. Configure the router credentials.
    //
    // Initialize all configuration fields to zero.
    wifi_config_t wifiConfig = {};

    strcpy((char*) wifiConfig.ap.ssid, ssid_);
    strcpy((char*) wifiConfig.ap.password, password_);
    wifiConfig.ap.max_connection = 1;
    wifiConfig.ap.pmf_cfg.required = false;
    wifiConfig.ap.authmode = WIFI_AUTH_WPA2_PSK;


    // 9. Set Wi-Fi mode to station.
    //
    // WIFI_MODE_Ap]P:
    // Connect to an existing router.
    //
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    // WIFI_MODE_AP:
    // ESP32 creates its own access point.

    // 10. Apply the Wi-Fi settings.
    ESP_ERROR_CHECK(esp_wifi_set_config(
        WIFI_IF_AP,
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

void WiFiAccessPoint::wifiEventHandler(
    void* arg,
    esp_event_base_t eventBase,
    int32_t eventId,
    void* eventData
) {

    // ESP-IDF calls this static function.
    //
    // Recover our actual C++ object using the
    // pointer originally passed during registration.
    auto* self = static_cast<WiFiAccessPoint*>(arg);

    // ----------------------------------------------
    // EVENT 1: WI-FI AP STARTED
    // ----------------------------------------------
    if(eventBase == WIFI_EVENT && eventId == WIFI_EVENT_AP_START){
        ESP_LOGI(TAG, "Creating WiFi Access Point");
    }

    // ----------------------------------------------
    // EVENT 2: WI-FI STA Connected to AP
    // ----------------------------------------------
    if (eventBase == WIFI_EVENT && eventId == WIFI_EVENT_AP_STACONNECTED) {
        ESP_LOGI(TAG, "Station Connected to ESP32C3");
        xEventGroupSetBits(
            self->wifiEventGroup_,
            WIFI_CONNECTED_BIT
        );
    }
    // ----------------------------------------------
    // EVENT 3: WI-FI IP adress assigned
    // ----------------------------------------------
    if (eventBase == IP_EVENT && eventId == IP_EVENT_ASSIGNED_IP_TO_CLIENT) {
        ESP_LOGI(TAG, "Station Connected to ESP32C3");
        xEventGroupSetBits(
            self->wifiEventGroup_,
            IP_RECEIVED_BIT
        );
        auto* event = static_cast<ip_event_assigned_ip_to_client_t *>(eventData);

        char ipBuffer[16];
        
        self->hostName_= event->hostname;
        esp_ip4_addr_t ip = event->ip;
        memcpy(self->macAddress_, event->mac, sizeof(self->macAddress_));
        snprintf(ipBuffer, sizeof(ipBuffer), IPSTR, IP2STR(&ip));
        self->ipAddress_ = ipBuffer;
        ESP_LOGI(TAG, "Assigned IP to client: '%s', MAC Address: MAC=" MACSTR ", HostName: '%s'",
             self->ipAddress_.c_str(), MAC2STR(event->mac), self->hostName_.c_str());
    }
    
    // ----------------------------------------------
    // EVENT 4: WI-FI DISCONNECTED
    // ----------------------------------------------
    if (eventBase == WIFI_EVENT && eventId == WIFI_EVENT_AP_STADISCONNECTED){ 
        ESP_LOGW(TAG, "Station disconnected, " MACSTR " ", MAC2STR(self->macAddress_));
        xEventGroupClearBits(self->wifiEventGroup_, WIFI_CONNECTED_BIT | IP_RECEIVED_BIT);
        xEventGroupSetBits(self->wifiEventGroup_, WIFI_FAIL_BIT);

    }
    // ----------------------------------------------
    // EVENT 3: WI-FI DISCONNECTED
    // ----------------------------------------------
}


// --------------------------------------------------
// CHECK CONNECTION STATUS
// --------------------------------------------------

bool WiFiAccessPoint::isConnected() {

    // The event group might not exist yet.
    if (wifiEventGroup_ == nullptr) {
        return false;
    }

    // Read the event group's current bits.
    EventBits_t bits =
        xEventGroupGetBits(wifiEventGroup_);
    // Bitwise AND checks whether the connected
    // bit is currently set.
    // currently wifi fail is unused here 
    if((bits & (WIFI_CONNECTED_BIT | IP_RECEIVED_BIT)) == (0b101)){
        return true;
    }
    else {
        return false;
    }
}


// --------------------------------------------------
// RETURN LOCAL IP ADDRESS
// --------------------------------------------------

std::string WiFiAccessPoint::getIPAddress() {


    // The event group might not exist yet.
    if (wifiEventGroup_ == nullptr) {
        return "";
    }

    // Read the event group's current bits.
    EventBits_t bits =
        xEventGroupGetBits(wifiEventGroup_);

    if ( (bits & IP_RECEIVED_BIT) == 0){
        return "";
    }
    else {
        return ipAddress_;
    }

}
