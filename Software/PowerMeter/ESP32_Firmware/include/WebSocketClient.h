
#pragma once

// Native ESP-IDF WebSocket client component.
#include "esp_websocket_client.h"

// ESP-IDF event definitions.
#include "esp_event.h"

// Atomic variables allow simple state flags to be
// safely accessed from different FreeRTOS tasks.
#include <atomic>

class WebSocketClient {
public:

    // Constructor takes the WebSocket server URI.
    //
    // Example:
    // "ws://192.168.1.100:8080"
    explicit WebSocketClient(const char* uri);

    // Initialize the client and start connecting.
    bool start();
     
    bool reConnect() {
        if (client_ != nullptr) {
            esp_websocket_client_destroy(client_);
            client_ = nullptr;
        }
        return start();
    }
    // Send a UTF-8 text message to the server.
    bool sendText(const char* message);

    bool sendFloat(float* data);

    // Check whether the WebSocket is connected.
    bool isConnected() const;

private:

    // The server address.
    const char* uri_;

    // Handle returned by the ESP-IDF WebSocket
    // client initialization function.
    //
    // We need this handle for sending messages,
    // starting, stopping, etc.
    esp_websocket_client_handle_t client_ = nullptr;

    // Stores the WebSocket connection status.
    std::atomic<bool> connected_{false};

    // Static event callback for ESP-IDF.
    static void websocketEventHandler(
        void* arg,
        esp_event_base_t eventBase,
        int32_t eventId,
        void* eventData
    );
};
