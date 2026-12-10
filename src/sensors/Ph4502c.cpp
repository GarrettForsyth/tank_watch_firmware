/**
 * Filename: Ph4502c.cpp
 * Author: Garrett Forsyth
 * Date: December 10 2026
 * Description: Reads the PH-4502C pH sensor module. See Ph4502c.h for wiring.
 */
#include "Ph4502c.h"
#include "config.h"
#include <Arduino.h>

// Typical PH-4502C response: 2.5V at pH 7, falling 0.18V per pH unit.
// As pH = slope * Po + offset: slope = -1 / 0.18, offset = 7 + 2.5 / 0.18.
constexpr float TYPICAL_VOLTS_AT_PH7 = 2.5f;
constexpr float TYPICAL_VOLTS_PER_PH = 0.18f;
constexpr float DEFAULT_SLOPE = -1.0f / TYPICAL_VOLTS_PER_PH;
constexpr float DEFAULT_OFFSET = 7.0f + TYPICAL_VOLTS_AT_PH7 / TYPICAL_VOLTS_PER_PH;

// The probe signal is noisy; average several reads per reading.
constexpr int SAMPLE_COUNT = 16;

Ph4502c::Ph4502c(uint8_t pin): SensorGPIO(pin) {
    _calibration = getOrDefaultPhCalibration(DEFAULT_SLOPE, DEFAULT_OFFSET);
}

void Ph4502c::begin() {
    pinMode(_pin, INPUT);
    analogSetPinAttenuation(_pin, ADC_11db);  // ~0-3.1V input range
    Serial.printf("[PH4502C] GPIO %u: slope %.3f, offset %.3f (%s)\n",
                  _pin, _calibration.slope, _calibration.offset,
                  _calibration.slope == DEFAULT_SLOPE && _calibration.offset == DEFAULT_OFFSET
                      ? "typical values, not calibrated" : "calibrated");
}

void Ph4502c::read() {
    // analogReadMilliVolts applies the chip's factory ADC calibration, which is
    // more accurate than scaling the raw 0-4095 value.
    uint32_t totalMv = 0;
    for (int i = 0; i < SAMPLE_COUNT; i++) {
        totalMv += analogReadMilliVolts(_pin);
    }
    const float pinVolts = (totalMv / (float)SAMPLE_COUNT) / 1000.0f;

    _lastPoVolts = pinVolts * PH4502C_DIVIDER_RATIO;
    _lastPh = _calibration.slope * _lastPoVolts + _calibration.offset;

#if LOG_READINGS
    Serial.printf("[PH4502C] GPIO %u: pin %.3f V -> Po %.3f V -> pH %.2f\n",
                  _pin, pinVolts, _lastPoVolts, _lastPh);
#endif
    if (!hasValidReading()) {
        // ex/ the D32 wire is loose (pin ~0V) or the probe is unplugged.
        Serial.printf("[PH4502C] GPIO %u: pH %.2f is outside 0-14; not publishing\n", _pin, _lastPh);
    }
}

bool Ph4502c::hasValidReading() {
    return _lastPh >= 0.0f && _lastPh <= 14.0f;
}

const SensorValue Ph4502c::getReading() {
    return SensorValue::ofFloat(_lastPh);
}

const char* Ph4502c::getModel() { return MODEL_NAME; }
const SensorType Ph4502c::getType() { return SensorType::Ph; }
