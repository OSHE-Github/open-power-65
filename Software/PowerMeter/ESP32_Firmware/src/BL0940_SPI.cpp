#include "BL0940_SPI.h"

BL0940_SPI::BL0940_SPI(float shunt, float reductionFactor, float voltageDivider, float frequency)
    : _shunt(shunt),
      _reductionFactor(reductionFactor),
      _voltageDivider(voltageDivider),
      _frequency(frequency),
       useHardware(
        #ifdef USE_HARDWARE
                true
        #else
                false
        #endif
      )
{

    //create spi object
}

BL0940_SPI::~BL0940_SPI() {
    //cleanup spi object
}

bool BL0940_SPI::begin() {
    //initialize spi object
    if(useHardware) {
        //TODO : Implement configuration of user mode
        //inlcudes tempeeratuer and alarm settings
        //initialize hardware spi
        //set frequencey
        //or initialize mode

    } else {
        //initialize software spi
    }

    //return true if successful
    _error = BL0940_OK;
    return true;
}

void BL0940_SPI::calibrate() {
    //calculate LSBs based on shunt and reduction factor
    //based on app note page 4
    //shunt is in mohms 
    _currentLSB = BL0940_VREF / (_shunt * BL0940_MAGIC_CURRENT);
    // calculate lsb based on vref magin number and voltage divider ration
    _voltageLSB = BL0940_VREF * _voltageDivider / BL0940_MAGIC_VOLT;


    //data sheet seems wrong here again
    _powerLSB = (BL0940_VREF  * BL0940_VREF * _reductionFactor) * _voltageDivider;
    _powerLSB /= BL0940_MAGIC_POWER*_shunt;

    _energyLSB = _powerLSB *.11650844f;
}

// return measurment parameters

float BL0940_SPI::getVoltageLSB() {
    return _voltageLSB;
}

float BL0940_SPI::getCurrentLSB() {
    return _currentLSB;
}

float BL0940_SPI::getPowerLSB() {
    return _powerLSB;
}

float BL0940_SPI::getEnergyLSB() {
    return _energyLSB;
}

// return max measurment parameters based on LSBs
float BL0940_SPI::getMaxCurrentRMS() {
    return .050f / _shunt;
}
float BL0940_SPI::getMaxCurrent() {
    return .035f / _shunt; 
}
float BL0940_SPI::getMaxVoltageRMS() {
    return .07f / _voltageDivider;
}

float BL0940_SPI::getMaxVoltage() {
    return .10f / _voltageDivider;
}

////////////////////////////////////////////////////////////
//
// READ ONLY REGISTERS
//

float BL0940_SPI::getIRMSFast() {
  //  datasheet p.19
  //  unsigned 24 bit
    uint32_t raw = readRegister(BL0940_REG_I_FAST_RMS);
    raw &= 0x00FFFFFF; // mask to 24 bits
    return raw * _currentLSB;
}

float BL0940_SPI::getIwave() {
  //  datasheet p.13
  //  signed 20 bit
    int32_t raw = readRegister(BL0940_REG_I_WAVE);
    raw &= 0x000FFFFF; // mask to 20 bits

    if (raw & 0x00080000) { // check if sign bit is set
        raw |= 0xFFF00000; // sign extend to 32 bits
    }

    return raw * _currentLSB;
}
float BL0940_SPI::getVWave() {
  //  datasheet p.13
  //  signed 20 bit
    int32_t raw = readRegister(BL0940_REG_V_WAVE);
    raw &= 0x000FFFFF; // mask to 20 bits

    if (raw & 0x00080000) { // check if sign bit is set
        raw |= 0xFFF00000; // sign extend to 32 bits
    }

    return raw * _voltageLSB;
}

float BL0940_SPI::getIRMS() {
  //  unsigned 24 bit
    uint32_t raw = readRegister(BL0940_REG_I_RMS);
    raw &= 0x00FFFFFF; // mask to 24 bits
    return raw * _currentLSB;
}

float BL0940_SPI::getVRMS() {
  //  unsigned 24 bit
    uint32_t raw = readRegister(BL0940_REG_V_RMS);
    raw &= 0x00FFFFFF; // mask to 24 bits
    return raw * _voltageLSB;
}

float BL0940_SPI::getWatt() {
  //  signed 24 bit
    int32_t raw = readRegister(BL0940_REG_WATT);
    raw &= 0x00FFFFFF; // mask to 24 bits

    if (raw & 0x00800000) { // check if sign bit is set
        raw |= 0xFF000000; // sign extend to 32 bits
    }

    return raw * _powerLSB;
}


// TODO going to have to implement this further to use cf pulse count 
uint32_t BL0940_SPI::getCFPulseCount()  //v
{
  //  unsigned 24 bit
  uint32_t raw = readRegister(BL0940_REG_CF_CNT);
  raw &= 0xFFFFFF;
  return raw;
}

float BL0940_SPI::getEnergy()  //v
{
  //  unsigned 24 bit
  uint32_t raw = readRegister(BL0940_REG_CF_CNT);
  raw &= 0xFFFFFF;
  return raw * _energyLSB;
}

float BL0940_SPI::getPhaseAngle()  //v
{
  //  datasheet p.20
  //  unsigned 16 bit
  uint32_t raw = readRegister(BL0940_REG_ANGLE);
  raw &= 0xFFFF;
  //  factor depends on 50 Hz or 60 Hz.  (AC_FREQ_SEL in MODE REGISTER, 50 default)
  //  factor depends on sampling freq. typical 1 MHz
  return raw * (2.0 * 3.14159 * _frequency * 1E-6);
}

/// TODO make sure to set in user mode if using external temperature
float BL0940_SPI::getIntTemperature()  //v
{
  //  datasheet p.20
  //  unsigned 10 bit
  uint32_t raw = readRegister(BL0940_REG_INT_TEMP);
  raw &= 0x3FF;
  float temperature = (170.0 / 448.0) * (raw / 2.0 - 32.0) - 45.0;
  return temperature;
}


//not implementing because i don't want to 
//float BL0940_SPI::getExtTemperature(); //v



//////////////////////////////////////////////////////////////
// 
// READ WRITE REGISTERS
//


uint16_t BL0940_SPI::getFastRMSControl(){
    uint16_t raw = readRegister(BL0940_REG_I_FAST_RMS_CTL);
    raw &= 0x7FFF;
    return raw;
}



//unchecked with data sheet
void BL0940_SPI::setFastRMSControl(uint16_t ctrl, bool half)  //v
{
  //  datasheet p.18/19
  //  unsigned 15 bits
  uint16_t raw = ctrl & 0x7FFF;
  if (half) raw |= 0x8000;  //  0 = half cycle, 1 = full cycle.
  writeRegister(BL0940_REG_I_FAST_RMS_CTL, raw);
}


//unchecked with data sheet
float BL0940_SPI::getCurrentRMSOffset()  //v
{
  //  datasheet p.18
  //  unclear signed or not => signed makes more sense for offset.
  int32_t raw = readRegister(BL0940_REG_I_RMSOS);
  raw &= 0xFF;
  return raw * (9.3132 * 32768);  //  2^15;
}

//unchecked with data sheet
void BL0940_SPI::setCurrentRMSOffset(float offset)  //v
{
  //  datasheet p.18
  //  unclear signed or not => signed makes more sense for offset.
  uint32_t raw = offset / (9.3132 * 32768);  //  2^15;
  if (raw > 255) raw = 255;
  writeRegister(BL0940_REG_I_RMSOS, raw);
}

//unchecked with data sheet
float BL0940_SPI::getPowerOffset()  //v
{
  //  datasheet p.15
  //  unsigned 8 bits  TODO
  uint32_t raw = readRegister(BL0940_REG_WATT_OS);
  float watt = raw * (8 * 3.05172);
  return watt;
}

//unchecked with data sheet
void BL0940_SPI::setPowerOffset(float deltaWatt) //v
{
  //  datasheet p.15
  //  unsigned 8 bits
  uint32_t raw = deltaWatt / (8 * 3.05172);
  if (raw > 255) raw = 255;
  writeRegister(BL0940_REG_WATT_OS, raw);
}

//unchecked with data sheet
float BL0940_SPI::getPowerCreep()  //v
{
  //  datasheet p.15
  //  unsigned 8 bits
  uint32_t raw = readRegister(BL0940_REG_WA_CREEP);
  raw &= 0xFF;
  float watt = raw * (8 * 3.0517578125);
  return watt;
}

//unchecked with data sheet
void BL0940_SPI::setPowerCreep(float watt) //v
{
  //  datasheet p.15
  //  unsigned 8 bits
  uint32_t raw = watt / (8 * 3.0517578125);
  if (raw > 255) raw = 255;
  writeRegister(BL0940_REG_WA_CREEP, raw);
}

uint16_t BL0940_SPI::getUserMode()  //v
{
  //  datasheet p.9+19
  uint16_t raw = readRegister(BL0940_REG_MODE);
  raw &= 0x1300;
  return raw;
}

void BL0940_SPI::setUserMode(uint16_t mode)  //v
{
  //  datasheet p.9+19
  //  limit to settable bits, reserved bits => 0.
  mode &= 0x1300;
  writeRegister(BL0940_REG_MODE, mode);
}

void BL0940_SPI::softReset()  //v
{
  // datasheet p.8
  //  24 bit magic number
  writeRegister(BL0940_REG_SOFT_RESET, 0x5A5A5A);
}

// TODO spi soft reset funcitn



uint8_t BL0940_SPI::getWriteProtect()
{
  // datasheet p.8
  //  8 bit magic number TODO
  uint8_t raw = readRegister(BL0940_REG_USR_WRPROT);
  return raw;
}

void BL0940_SPI::setWriteProtect(bool wp)
{
  // datasheet p.8
  //  8 bit magic number
  writeProtect = wp;
  writeRegister(BL0940_REG_USR_WRPROT, wp ? 0 : 0x55);
}

/**
 * 
 * 
 * 
 * uint16_t BL0940_SPI::getTemperatureControl()
{
  //  datasheet p.22
  //  unsigned 16 bits TODO
  uint16_t raw = readRegister(BL0940_REG_TEMP_CTRL);
  raw &= 0xFFFF;
  return raw;
}

void BL0940_SPI::setTemperatureControl(uint16_t ctrl)
{
  //  datasheet p.22
  //  unsigned 16 bits TODO
  writeRegister(BL0940_REG_TEMP_CTRL, ctrl);
}

uint16_t BL0940_SPI::getExtTempGain()
{
  //  datasheet p.23
  //  unsigned 16 bits TODO
  uint16_t raw = readRegister(BL0940_REG_TPS2_GAIN);
  raw &= 0xFFFF;
  return raw;
}

void BL0940_SPI::setExtTempGain(uint16_t gain)
{
  //  datasheet p.23
  //  unsigned 16 bits TODO
  writeRegister(BL0940_REG_TPS2_GAIN, gain);
}

uint16_t BL0940_SPI::getExtTempOffset()
{
  //  datasheet p.23
  //  unsigned 16 bits TODO
  uint16_t raw = readRegister(BL0940_REG_TPS2_OS);
  raw &= 0xFFFF;
  return raw;
}

void BL0940_SPI::setExtTempOffset(uint16_t offset)
{
  //  datasheet p.23
  //  unsigned 16 bits
  writeRegister(BL0940_REG_TPS2_OS, offset);
}
 * 
 */
// 


// SPI Functions


