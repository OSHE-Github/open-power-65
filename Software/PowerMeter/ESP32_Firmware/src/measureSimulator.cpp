
#include <cmath>
#include <cstdint>
#include <numbers>
#include "measureSimulator.h"

float x = 0.0f;
/**
 * not good because it uses the same global pointer
 */
float pi_f = std::numbers::pi_v<float>;

void createSinWaveArray(float* samples, size_t count) {
    constexpr float PI = 3.14159265358979323846f;

    for (size_t i = 0; i < count; i++) {
        samples[i] =  169.72 * sinf(2.0f * PI * 60.0f * i / 7800.0f);
    }
}

/*
    return x from range 4.75 to 3.25
*/
float* getDCVoltage(){
    x = rand() % 50; //0-99
    x /=100;
    x+=4.75;
    return &x;
}

/**
 * return x from range 2.75 to 3.25
 */
float* getDCCurrent(){
     x = rand() % 50; //0-99
    x/=100;
    x+=14.75;
    return &x;
}

float* getAC_V_RMS(){
     x = rand() % 100; //0-99
    x/=100;
    x+=119.5;
    return &x;
}

float* getAC_I_RMS(){
     x = rand() % 10; //0-99
    x/=1000;
    x+=.5;
    return &x;
}

float* getACPower(){
     x = *getAC_V_RMS() * *getAC_I_RMS();
    return &x;
}

float* getDCPower(){
     x = *getDCVoltage() * *getDCCurrent();
    return &x;
}

float* getEfficiency(){
     x = *getACPower() / *getDCPower();
    return &x;
}

float *getInternalTemp(){
     x = rand() % 100; //0-99
    x/=10;
    x+=20;
    return &x;
}



