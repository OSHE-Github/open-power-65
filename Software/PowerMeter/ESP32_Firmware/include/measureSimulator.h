#pragma once

#include <random>

void createSinWaveArray(float* samples, size_t count);
float* getDCVoltage();
float* getDCCurrent();
float* getAC_V_RMS();
float* getAC_I_RMS();
float* getACPower();
float* getDCPower();
float* getEfficiencey();
float* getInternalTemp();
