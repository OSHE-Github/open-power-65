
idf_component_register(
    SRCS
        "main.cpp"
        "WiFiStation.cpp"
        "WebSocketClient.cpp"
        "measureSimulator.cpp"
        "WiFiAccessPoint.cpp"

    INCLUDE_DIRS
        "../include"

    REQUIRES
        esp_wifi
        esp_event
        esp_netif
        nvs_flash
        espressif__esp_websocket_client
)