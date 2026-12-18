#include "alarm_logic.h"

AlarmState evaluateTemperature(float temperature)
{
    if (temperature < kLowTempLimitC) {
        return AlarmState::LOW_TEMPERATURE;
    }
    if (temperature > kHighTempLimitC) {
        return AlarmState::HIGH_TEMPERATURE;
    }
    return AlarmState::NORMAL;
}

const char *alarmStateName(AlarmState state)
{
    switch (state) {
        case AlarmState::NORMAL:           return "NORMAL";
        case AlarmState::LOW_TEMPERATURE:  return "LOW_TEMPERATURE";
        case AlarmState::HIGH_TEMPERATURE: return "HIGH_TEMPERATURE";
        default:                           return "NORMAL";
    }
}
