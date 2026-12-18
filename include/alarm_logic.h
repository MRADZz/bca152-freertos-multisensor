#pragma once

constexpr float kLowTempLimitC = 18.0f;
constexpr float kHighTempLimitC = 30.0f;

enum class AlarmState {
    NORMAL,
    LOW_TEMPERATURE,
    HIGH_TEMPERATURE
};

AlarmState evaluateTemperature(float temperature);
const char *alarmStateName(AlarmState state);
