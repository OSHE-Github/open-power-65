
#include "WebSocketClient.h"

#include "esp_log.h"
#include "esp_err.h"

#include <cstring>

// Logging tag for WebSocket messages.
static const char* TAG = "WebSocketClient";


// --------------------------------------------------
// CONSTRUCTOR
// --------------------------------------------------

WebSocketClient::WebSocketClient(const char* uri)
    : uri_(uri) {

    // Store the URI pointer.
    //
    // The URI string must remain valid during
    // initialization of the WebSocket client.
}


// --------------------------------------------------
// INITIALIZE AND START WEBSOCKET CLIENT
// --------------------------------------------------

bool WebSocketClient::start() {

    // Log the current state of the client handle.
    ESP_LOGI(
        TAG,
        "start() called. client_ = %p",
        static_cast<void*>(client_)
    );

    // Prevent initializing the same client twice.
    if (client_ != nullptr) {
        ESP_LOGW(TAG, "Client already initialized");
        return false;
    }

    // 1. Create the WebSocket configuration.
    //
    // Zero-initialize the structure so unspecified
    // fields use their default values.
    esp_websocket_client_config_t config = {};

    config.enable_close_reconnect = true;
    
    config.disable_auto_reconnect = false;

    // Wait 3000 milliseconds between reconnect attempts.
    config.reconnect_timeout_ms = 3000;

// Timeout for network operations.
    config.network_timeout_ms = 10000;

    // 2. Specify the WebSocket server address.
    //
    // Example:
    // ws://192.168.1.100:8080
    //
    // The WebSocket library uses this URI to
    // determine the server, port, and protocol.
    config.uri = uri_;

    // 3. Initialize the WebSocket client.
    //
    // This allocates resources and returns a
    // handle to the new client.
    //
    // It does NOT establish a connection yet.
    client_ = esp_websocket_client_init(&config);

    if (client_ == nullptr) {
        ESP_LOGE(TAG, "Client initialization failed");
        return false;
    }

    // 4. Register the WebSocket event callback.
    //
    // WEBSOCKET_EVENT_ANY means our callback
    // receives all WebSocket event types.
    //
    // We pass "this" so the callback can recover
    // the correct C++ object.
    esp_err_t err = esp_websocket_register_events(
        client_,
        WEBSOCKET_EVENT_ANY,
        &WebSocketClient::websocketEventHandler,
        this
    );

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Event registration failed");

        esp_websocket_client_destroy(client_);
        client_ = nullptr;

        return false;
    }

    // 5. Start the WebSocket client.
    //
    // This starts the client's internal processing
    // task and begins the connection process.
    //
    // Actual connection success will be reported
    // through WEBSOCKET_EVENT_CONNECTED.
    err = esp_websocket_client_start(client_);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start WebSocket");

        esp_websocket_client_destroy(client_);
        client_ = nullptr;

        return false;
    }

    ESP_LOGI(
        TAG,
        "WebSocket connection requested: %s",
        uri_
    );

    // Startup succeeded; connection is pending.
    return true;
}


// --------------------------------------------------
// WEBSOCKET EVENT CALLBACK
// --------------------------------------------------

void WebSocketClient::websocketEventHandler(
    void* arg,
    esp_event_base_t eventBase,
    int32_t eventId,
    void* eventData
) {

    // Recover the C++ object from the pointer
    // passed during event registration.
    auto* self = static_cast<WebSocketClient*>(arg);

    // The WebSocket event data structure contains
    // information such as received payloads.
    auto* data =
        static_cast<esp_websocket_event_data_t*>(eventData);

    switch (eventId) {

        // ------------------------------------------
        // WEBSOCKET CONNECTED
        // ------------------------------------------
        case WEBSOCKET_EVENT_CONNECTED:

            // WebSocket handshake completed.
            //
            // We can now send and receive messages.
            self->connected_.store(true);

            ESP_LOGI(TAG, "WebSocket connected!");
            break;


        // ------------------------------------------
        // WEBSOCKET DISCONNECTED
        // ------------------------------------------
        case WEBSOCKET_EVENT_DISCONNECTED:

            // The connection is no longer active.
            self->connected_.store(false);

            ESP_LOGW(TAG, "WebSocket disconnected");
            break;

        // ------------------------------------------
        // WEBSOCKET DISCONNECTED
        // ------------------------------------------
        case WEBSOCKET_EVENT_CLOSED:

            // The connection is no longer active.
            self->connected_.store(false);

            ESP_LOGW(TAG, "WebSocket connection closed");
            break;

        // ------------------------------------------
        // INCOMING WEBSOCKET DATA
        // ------------------------------------------
        case WEBSOCKET_EVENT_DATA:

            // A WebSocket frame, or part of a frame,
            // has arrived from the server.
            //
            // This starter prints received text
            // directly to the serial monitor.
            //
            // A production implementation may need
            // to reassemble fragmented messages.

            if (data != nullptr &&
                data->op_code == 0x01 &&
                data->data_ptr != nullptr &&
                data->data_len > 0) {

                // %.*s prints at most data_len bytes.
                //
                // This is useful because incoming
                // WebSocket payloads are not guaranteed
                // to be null-terminated C strings.
                ESP_LOGI(
                    TAG,
                    "Received: %.*s",
                    data->data_len,
                    data->data_ptr
                );
            }

            break;


        // ------------------------------------------
        // WEBSOCKET ERROR
        // ------------------------------------------
        case WEBSOCKET_EVENT_ERROR:

            ESP_LOGE(TAG, "WebSocket error");
            break;


        // ------------------------------------------
        // OTHER EVENTS
        // ------------------------------------------
        default:

            // Other events do not require special
            // application behavior in this starter.
            break;
    }
}


// --------------------------------------------------
// SEND TEXT MESSAGE
// --------------------------------------------------

bool WebSocketClient::sendText(const char* message) {

    // The client must exist and be connected.
    if (client_ == nullptr || !isConnected()) {
        ESP_LOGW(
            TAG,
            "Cannot send: WebSocket disconnected"
        );
        return false;
    }

    // Determine the length of our message.
    //
    // strlen excludes the null terminator.
    int length = static_cast<int>(strlen(message));

    // Send one UTF-8 text WebSocket message.
    //
    // Arguments:
    //
    // client_    -> WebSocket client handle
    // message    -> Pointer to data
    // length     -> Number of bytes
    // timeout    -> Maximum FreeRTOS wait time
    //
    // The timeout is expressed in RTOS ticks.
    int result = esp_websocket_client_send_text(
        client_,
        message,
        length,
        pdMS_TO_TICKS(1000)
    );

    // Negative result means an error occurred.
    if (result < 0) {
        ESP_LOGE(TAG, "Failed to send message");
        return false;
    }

    ESP_LOGI(TAG, "Sent: %s", message);

    return true;
}


// --------------------------------------------------
// SEND TEXT MESSAGE
// --------------------------------------------------

bool WebSocketClient::sendFloat(float *data) {

    // The client must exist and be connected.
    if (client_ == nullptr || !isConnected()) {
        ESP_LOGW(
            TAG,
            "Cannot send: WebSocket disconnected"
        );
        return false;
    }

    // Determine the length of our message.
    //
    // strlen excludes the null terminator.
    // Send one UTF-8 text WebSocket message.
    //
    // Arguments:
    //
    // client_    -> WebSocket client handle
    // message    -> Pointer to data
    // length     -> Number of bytes
    // timeout    -> Maximum FreeRTOS wait time
    //

    int result =  esp_websocket_client_send_bin(client_,
        reinterpret_cast<const char*>(data),
        135*sizeof(float),
        pdMS_TO_TICKS(1000)
    );

    // Negative result means an error occurred.
    if (result < 0) {
        ESP_LOGE(TAG, "Failed to send message");
        return false;
    }

   // ESP_LOGI(TAG, "Sent: %f", *data);

    return true;
}

// --------------------------------------------------
// QUERY CONNECTION STATE
// --------------------------------------------------

bool WebSocketClient::isConnected() const {

    // Make sure the WebSocket client exists.
    if (client_ == nullptr) {
        return false;
    }

    // Ask the ESP-IDF WebSocket library directly
    // whether its connection is established.
    //
    // This avoids relying on our own potentially
    // outdated connected_ boolean.
    return esp_websocket_client_is_connected(client_);
}
