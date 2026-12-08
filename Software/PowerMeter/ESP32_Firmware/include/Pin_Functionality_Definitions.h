#pragma once
#include <stdint.h> 

// Use SPI or fake it
#define USE_HARDWARE true
//Harware SPI PINS

#if USE_HARDWARE
static constexpr uint8_t PIN_NUM_MISO = 2;
static constexpr uint8_t PIN_NUM_MOSI = 7;
static constexpr uint8_t PIN_NUM_SCLK = 6;
static constexpr int PIN_NUM_CF = 5;
#else
// PIN_NUM_CS is not used.

//Software SPI PINS debug
static constexpr uint8_t PIN_NUM_MISO = 0;
static constexpr uint8_t PIN_NUM_MOSI = 1;
static constexpr uint8_t PIN_NUM_SCLK = 3;
//CF pin for alarms or energy pulses
static constexpr int PIN_NUM_CF = 5;
#endif


#define MOCK_SAMPLES = true

#ifdef MOCK_SAMPLES
static constexpr float SAMPLE_RATE = 78000.0f;
static constexpr float FREQUENCY = 60.0f;
#endif

#define USESTA false

#if USESTA == true
static constexpr char WIFI_SSID[] = "NETGEAR15";
static constexpr char WIFI_PASSWORD[] = "smoothdaisy013";
// static constexpr char WIFI_SSID[] = "Medium Cats";
// static constexpr char WIFI_PASSWORD[] = "nearbymarket594";
#else
static constexpr char WIFI_SSID[] = "Medium Cats";
static constexpr char WIFI_PASSWORD[] = "nearbymarket594";
#endif