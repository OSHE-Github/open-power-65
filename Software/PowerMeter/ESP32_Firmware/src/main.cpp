
#include "WebSocketClient.h"
#include "Pin_Functionality_Definitions.h"
#include  "measureSimulator.h"
#include "esp_timer.h"
#include "driver/gptimer.h"

#include "esp_log.h"
#include "nvs_flash.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "esp_heap_caps.h"
#if USESTA == 1
#include "WiFiStation.h"
#else
#include "WiFiAccessPoint.h"
#endif

// --------------------------------------------------
// USER CONFIGURATION
// --------------------------------------------------

// SSID and password of your existing Wi-Fi router.
// static constexpr char WIFI_SSID[] = "MichiganTechOpen";

// static constexpr char WIFI_PASSWORD[] = "";


// IP address and port of the WebSocket server.
//
// Replace this with your COMPUTER'S local IP address
// and the TCP port used by your WebSocket server.
// static constexpr char WEBSOCKET_URI[] =
//     "ws://192.168.1.159:8080";

static constexpr char WEBSOCKET_URI[64] =
    "ws://192.168.1.159:8080";
static char uri[64];


// Logging tag.
static const char* TAG = "MAIN";



////////////////////////////////////////////////////
//////////FREERTOS TASKS////////////////////////////
////////////////////////////////////////////////////

// queue of waveform data received live
QueueHandle_t voltageWaveForm = nullptr;

//size of queue 
constexpr size_t WAVEFORM_SAMPLES = 130;
constexpr size_t TOTAL_SAMPLES = 135;

//sample array that is supplied by mock
float sinSamples[TOTAL_SAMPLES] = {};

bool readMeasurment = false;

// timer used for syncing mock measurments 
gptimer_handle_t timer = nullptr;



//task handle to control task this is passed in x task create 
TaskHandle_t measurementTaskHandle = nullptr;
//task handle to control sending overr websocket
TaskHandle_t webSocketTaskHandle = nullptr;

/**
 * @brief task responsible for communicating to connected device
 * via websocket
 * 
 * @param pointer to websocket client
 * 
 * 
 */
void webSocketTask(void* parameter){
    float receivedSamples[135];
    WebSocketClient* websocket = static_cast<WebSocketClient*>(parameter);
    while(true){
        if(xQueueReceive(voltageWaveForm,receivedSamples,portMAX_DELAY)==pdTRUE){
            if(websocket->isConnected()){
                websocket->sendFloat(receivedSamples);
            }
        }
    }
    
}
/**
 * @brief task used to get mock data from measure simulator
 * runs when gp timer gives up simulated semaphore
 */
void measurementTask(void* parameter) {

    int i = 0;
    int x = 0;
    uint32_t droppedSamples = 0;
    while (true) {

        // Wait for a notification
        ulTaskNotifyTake(pdFALSE, portMAX_DELAY);
        sinSamples[130]=*getInternalTemp();
        sinSamples[131]=*getDCVoltage();
        sinSamples[132]=*getDCCurrent();
        sinSamples[133]=*getAC_V_RMS();
        sinSamples[134]=*getAC_I_RMS();
        xQueueSend(voltageWaveForm, sinSamples, 0);
    }
}

/**
 * @brief timer call back used to control how the measurment task runs
 * takes task handle from  measurment task to wake task up
 * @param  measurementTaskHandle
 */
static bool IRAM_ATTR timerCallback(
    gptimer_handle_t timer,
    const gptimer_alarm_event_data_t* event,
    void* user_data
) {

    //convert param into task handle
    TaskHandle_t task =
        static_cast<TaskHandle_t>(user_data);

    
    BaseType_t higherPriorityTaskWoken = pdFALSE;

    //wakeup tas and modify value for context switching
    vTaskNotifyGiveFromISR(
        task,
        &higherPriorityTaskWoken
    );
    // if it returns true interrupt higher priority task
    return higherPriorityTaskWoken == pdTRUE;
}



/**
 * @brief configure gp timer
 */
void initializeTimer(){
    // 1. Configure timer
    gptimer_config_t config = {};
    config.clk_src = GPTIMER_CLK_SRC_DEFAULT;
    config.direction = GPTIMER_COUNT_UP;
    config.resolution_hz = 10000000;// 10 MHz
     

    ESP_ERROR_CHECK(
        gptimer_new_timer(&config, &timer)
    );

    // 2. Register callback
    gptimer_event_callbacks_t callbacks = {};

    callbacks.on_alarm = timerCallback;

    ESP_ERROR_CHECK(
        gptimer_register_event_callbacks(
            timer,
            &callbacks,
            measurementTaskHandle
        ));
        // 3. Configure repeating alarm
    gptimer_alarm_config_t alarm = {};

    alarm.alarm_count = 166660;
    alarm.reload_count = 0;
    alarm.flags.auto_reload_on_alarm = true;

    ESP_ERROR_CHECK(
        gptimer_set_alarm_action(timer, &alarm)
    );

    // 4. Start timer
    ESP_ERROR_CHECK(gptimer_enable(timer));
    ESP_ERROR_CHECK(gptimer_start(timer));
}


// --------------------------------------------------
// MAIN APPLICATION ENTRY POINT
// --------------------------------------------------

// ESP-IDF calls app_main() after the system starts.
//
// Even though this is C++, ESP-IDF expects app_main()
// to have C linkage.
extern "C" void app_main(void) {

    // ----------------------------------------------
    // STEP 1: INITIALIZE NVS
    // ----------------------------------------------

    // NVS = Non-Volatile Storage.
    //
    // The Wi-Fi driver uses NVS internally for
    // persistent configuration and calibration
    // information.
    esp_err_t ret = nvs_flash_init();

    // Handle incompatible or full NVS partitions.
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {

        // Erase the NVS partition, then retry.
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }

    ESP_ERROR_CHECK(ret);


    // STEP 2: CREATE WI-FI STATION OBJECT
    // ----------------------------------------------

    // The constructor stores our router credentials.
    #if USESTA==1
    WiFiStation wifi(WIFI_SSID, WIFI_PASSWORD);
    #else
    WiFiAccessPoint wifi(WIFI_SSID, WIFI_PASSWORD);
    #endif


    // Initialize the network and start connecting.
    if (!wifi.start()) {
        ESP_LOGE(TAG, "Failed to start Wi-Fi");
        return;
    }

    // @todo potentially get rid
    // uint8_t mac[6];
    //     esp_wifi_get_mac(WIFI_IF_STA, mac);

    //     ESP_LOGI(TAG, "MAC: %02X:%02X:%02X:%02X:%02X:%02X",
    //         mac[0], mac[1], mac[2],
    //         mac[3], mac[4], mac[5]);



        // ----------------------------
    // ----------------------------------------------
    // STEP 3: WAIT UNTIL WI-FI HAS AN IP ADDRESS
    // ----------------------------------------------

    // We could use an event group wait here,
    // but periodically checking is easy to follow.
    //
    // vTaskDelay yields the CPU to other FreeRTOS
    // tasks while we wait.
    while (!wifi.isConnected()) {

        ESP_LOGI(TAG, "Waiting for Wi-Fi...");

        vTaskDelay(pdMS_TO_TICKS(500));
    }

    vTaskDelay(pdMS_TO_TICKS(2000));
    ESP_LOGI(
        TAG,
        "Wi-Fi connected. IP: %s",
        wifi.getIPAddress().c_str()
    );


    // ----------------------------------------------
    // STEP 4: CREATE WEBSOCKET CLIENT OBJECT
    // ----------------------------------------------

    // We pass the server URI into our class.
    //
    // The WebSocket object does not need to know
    // the router's SSID or password.
    #if USESTA == 1
    snprintf(uri, sizeof(uri), "ws://%s:8080", "192.168.1.2");
    WebSocketClient websocket(uri);
    #else
    snprintf(uri, sizeof(uri), "ws://%s:8080", wifi.getIPAddress().c_str());
    WebSocketClient websocket(uri);
    #endif

    // ----------------------------------------------
    // STEP 5: START WEBSOCKET CONNECTION
    // ----------------------------------------------

    if (!websocket.start()) {
        ESP_LOGE(TAG, "WebSocket startup failed");
        return;
    }

    #ifdef MOCK_SAMPLES
    createSinWaveArray(sinSamples, WAVEFORM_SAMPLES);
    #endif
    // ----------------------------------------------
    // STEP 6: MAIN APPLICATION LOOP
    // ----------------------------------------------

    // app_main is running in a FreeRTOS task.
    //
    // We can use a normal infinite loop as long
    // as we regularly yield or block.
    
    
     // ----------------------------------------------
    // Queue creation timer creation rtos task intialization 
    // ----------------------------------------------

    voltageWaveForm = xQueueCreate(10, 135 * sizeof(float));
    ESP_LOGI("MAIN", "Free heap: %u bytes",
         (unsigned)esp_get_free_heap_size());

    ESP_LOGI("MAIN", "Largest free block: %u bytes",
         (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

    BaseType_t result = xTaskCreate(measurementTask, "MeasurementTask",
         4096*10, nullptr, 5, 
         &measurementTaskHandle
    );

    

    if (result != pdPASS){
        ESP_LOGE(TAG,"Failed to create measure task");
    }
    ESP_LOGI("MAIN", "Free heap: %u bytes",
         (unsigned)esp_get_free_heap_size());

    ESP_LOGI("MAIN", "Largest free block: %u bytes",
         (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

    BaseType_t result1 = xTaskCreate(webSocketTask, "WebSocketTask",
        4096*5, &websocket, 6, 
        nullptr
    );
    
    


    if (result1!=pdPASS){
        ESP_LOGE(TAG,"Failed to create websocket task");
    }

    initializeTimer();

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
