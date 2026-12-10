/**
 * Filename: Ph4502c.h
 * Author: Garrett Forsyth
 * Date: December 10 2026
 * Description: Declarations for the PH-4502C pH sensor module.
 *
 * Wiring: V+ to 5V (VIN), G to GND, Po through a voltage divider to the GPIO.
 * Po can reach 5V, above the ESP32's 3.3V limit, so it is halved by two equal
 * resistors (PH4502C_DIVIDER_RATIO). To and Do are not used.
 *
 * Po is about 2.5V at pH 7 (set with the trim pot nearest the BNC socket) and
 * falls as pH rises, typically ~0.18V per pH unit. Until the probe is
 * calibrated (stored with PhCalibration), those typical values are used.
 */
#pragma once
#include "SensorGPIO.h"
#include "calibration/PhCalibration.h"

class Ph4502c : public SensorGPIO {
public:
    Ph4502c(uint8_t pin);

    void begin() override;
    void read() override;
    const SensorValue getReading() override;
    const SensorType getType() override;
    const char* getModel() override;
    bool hasValidReading() override;
    ~Ph4502c() {};

    /** Po voltage (after undoing the divider) from the last read, for calibration. */
    float getLastPoVolts() const { return _lastPoVolts; }

private:
    const char* MODEL_NAME = "PH4502C";
    PhCalibration _calibration;
    float _lastPoVolts = 0;
    float _lastPh = 0;
};
