#pragma once

#include "driver/spi_master.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "driver/gpio.h"
#include "Pin_Functionality_Definitions.h"


/**
 * Class that owns Bl0940 object
 * manages acccessing desired measurements from measurment sensor
 * manages spi communication
 */
// spi defines
#define BL0940_SPI_HOST = HSPI_HOST;
class BL0940_SPI{
public:

// Ye old consructor
BL0940_SPI(float whshunt, float reductionFactor = 1.0f, float voltageDivider, float frequency = 60.0f );

bool begin();

// Assists in translating raw values to current or voltage
void calibrate();
// direct calibration of the least sig bits per measurment
float getVoltageLSB();
float getCurrentLSB();
float getPowerLSB();
float getEnergyLSB();

// dervied from calibration data 
float getMaxCurrent();
float getMaxVoltage();
float getMaxCurrentRMS();
float getMaxVoltageRMS();

// Read only Registers
float getIRMSFast();
float getIwave();
float getVWave();
float getIRMS();
float getVRMS();
float getWatt();
uint32_t getCFPulseCount();
float getEnergy();     //  kWh
float getPhaseAngle();
//  10 bits
float getIntTemperature();
float getExtTemperature();

//Read Write Registers
//15 bits fast rms threshold time
uint16_t getFastRMSControl();
 //0 = half cycle, 1 = full cycle.
void setFastRMSControl(uint16_t ctrl, bool half = false);

// offset in Ams
float getCurrentRMSOffset();
void setCurrentRMSOffset(float offset);

 //  watt = offset in Watt.
float    getPowerOffset();
void     setPowerOffset(float deltaWatt);
 //  watt = creep level in Watt.
float    getPowerCreep();
void     setPowerCreep(float watt);


 //  bit masks see above
  //  mode = 0x0000 .. 0xFFFF
  uint16_t getUserMode();
void setUserMode(uint16_t mode);
//  reset
void softReset();
  //  true  = write protected
  //  false = write allowed
uint8_t getWriteProtect();
void setWriteProtect(bool wp);


uint16_t getTemperatureControl();
void setTemperatureControl(uint16_t ctrl);
//  TODO bit masks? + doc.
uint16_t getExtTempGain();
void setExtTempGain(uint16_t gain);
//  TODO bit masks? + doc.
uint16_t getExtTempOffset();
void setExtTempOffset(uint16_t offset);



//spi functions

//error 
int      getLastError();
uint32_t errorCount() { return _errorCount; };

private:

//access actual chip
int writeRegister(uint8_t regAddr, uint32_t value);
uint32_t readRegister(uint8_t regAddr);




//
//  ERROR CONSTANTS
//
int _error = 0;
int _errorCount = 0;
static constexpr uint8_t BL0940_OK = 0;
static constexpr uint8_t BL0940_ERR_WRITE = -1;
static constexpr uint8_t BL0940_ERR_READ = -2;
static constexpr uint8_t BL0940_ERR_CHECKSUM = -3;

static constexpr int BL0940_SPI_MAX_SPEED = 900000;


float _shunt;
float _voltageDivider;
float _reductionFactor;
float _frequency;
float    _powerLSB      = 1.0;
float    _voltageLSB    = 1.0;
float    _currentLSB    = 1.0;
float    _energyLSB     = 1.0;

const bool useHardware;
bool writeProtect = false;


//  REGISTERS
//  datasheet page 8. checked.
//
//      NAME                                NUMBER       BITS    RW   checked
//-------------------------------------------------------------------
static constexpr uint8_t BL0940_REG_I_FAST_RMS               = 0x00;     //  24     RO
static constexpr uint8_t BL0940_REG_I_WAVE                   = 0x01;     //  20s    RO     v
static constexpr uint8_t BL0940_REG_V_WAVE                   = 0x03;     //  20s    RO     v
static constexpr uint8_t BL0940_REG_I_RMS                    = 0x04;     //  24     RO
static constexpr uint8_t BL0940_REG_V_RMS                    = 0x06;     //  24     RO
static constexpr uint8_t BL0940_REG_WATT                     = 0x08;     //  24s    RO     v
static constexpr uint8_t BL0940_REG_CF_CNT                   = 0x0A;     //  24     RO
static constexpr uint8_t BL0940_REG_ANGLE                    = 0x0C;     //  16     RO
static constexpr uint8_t BL0940_REG_INT_TEMP                 = 0x0E;     //  10     RO
static constexpr uint8_t BL0940_REG_EXT_TEMP                 = 0x0F;     //  10     RO

//  RW REG
static constexpr uint8_t BL0940_REG_I_FAST_RMS_CTL           = 0x10;     //  16     RW
static constexpr uint8_t BL0940_REG_I_RMSOS                  = 0x12;     //   8     RW
static constexpr uint8_t BL0940_REG_WATT_OS                  = 0x15;     //   8     RW
static constexpr uint8_t BL0940_REG_WA_CREEP                 = 0x17;     //   8     RW
static constexpr uint8_t BL0940_REG_MODE                     = 0x18;     //  16     RW
static constexpr uint8_t BL0940_REG_SOFT_RESET               = 0x19;     //  24     RW
static constexpr uint8_t BL0940_REG_USR_WRPROT               = 0x1A;     //   8     RW
static constexpr uint8_t BL0940_REG_TEMP_CTRL                = 0x1B;     //  16     RW
static constexpr uint8_t BL0940_REG_TPS2_GAIN                = 0x1C;     //   8     RW
static constexpr uint8_t BL0940_REG_TPS2_OS                  = 0x1D;     //   8     RW


//
//  MODE REGISTER (0x18) BIT MASKS
//  read datasheet page 9 for details
//  other bits are reserved.
//
static constexpr uint16_t BL0940_MODE_RMS_UPDATE_400MS    = 0x0000;  //  default
static constexpr uint16_t BL0940_MODE_RMS_UPDATE_800MS    = 0x0100;
static constexpr uint16_t BL0940_MODE_AC_FREQUENCY_50HZ   = 0x0000;  //  default
static constexpr uint16_t BL0940_MODE_AC_FREQUENCY_60HZ   = 0x0200;
static constexpr uint16_t BL0940_MODE_CF_ENERGY           = 0x0000;  //  default
static constexpr uint16_t BL0940_MODE_CF_ALARM            = 0x1000;

//
//
//  TEMPERATURE CONTROL REGISTER (0x1B) BIT MASKS
//  read datasheet page 10 for details
//bit 16
static constexpr uint16_t BL0940_TEMP_SWITCH_ON                    = 0x1000;    //Mesure Temp yes
static constexpr uint16_t BL0940_TEMP_SWITCH_OFF                   = 0x0000;   //Mesure Temp no
//bit 15
//also set when using USERMODE[12]
//"First set MODE[12]=1, and then set TPS_CTRL[14]=0, then CF pin is turned on to output external
//temperature alarm indicator." -el glorious data sheet
//CF pin is always active
static constexpr uint16_t BL0940_ALARM_SWITCH_ON                   = 0x800;   //Temp alarm yes
static constexpr uint16_t BL0940_ALARM_SWITCH_OFF                  = 0x0000;  //Over current and leakage alarm on
//bit 14-13
//user internal or external temp sensor external temp sensor needs vt pin connected
static constexpr uint16_t BL0940_TEMP_SELECT_AUTO                  = 0x0000;
static constexpr uint16_t BL0940_TEMP_SELECT_INTERNAL              = 0x2000;
static constexpr uint16_t BL0940_TEMP_SELECT_EXTERNAL              = 0x3000;
//bits 12:11
static constexpr uint16_t BL0940_TEMP_MEASUREMENT_INTERVAL_DEFAULT = 0x0000;  //50ms 
static constexpr uint16_t BL0940_TEMP_MEASUREMENT_INTERVAL_DEFAULT = 0x0400;  //100ms
static constexpr uint16_t BL0940_TEMP_MEASUREMENT_INTERVAL_DEFAULT = 0x0800;  //200ms
static constexpr uint16_t BL0940_TEMP_MEASUREMENT_INTERVAL_DEFAULT = 0x0900;  //400ms
//bits 10:1
//alarm threshold configure if using 

//Calibration Numbers

static constexpr float BL0940_VREF           = 1.218f;
static constexpr float BL0940_MAGIC_CURRENT  = 324004000;
static constexpr float BL0940_MAGIC_VOLT     = 79931000;

// library appears to be wrong heare
static constexpr float BL0940_MAGIC_POWER    = 4046000;
};