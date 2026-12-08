#pragma once


#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#define constexpr QueueSize = 7800;

class Measure{

private:
    struct AC_Data{
        float voltage;
        float current;
        float power;
        float energy;
    };
    struct DC_Data{
        float voltage;
        float current;
        float power;
        float energy;
    };
    float temp;
    QueueHandle_t voltage_waveform;
    QueueHandle_t current_waveform;
public:
    void updateDC_Data();
    void updateDC_Data();
    /**
     * 
     * what if we create 
     */
};