#include "display_mode.h"

DisplayMode nextDisplayMode(DisplayMode mode)
{
    switch (mode) {
        case DisplayMode::TEMPERATURE: return DisplayMode::HUMIDITY;
        case DisplayMode::HUMIDITY:    return DisplayMode::LIGHT;
        case DisplayMode::LIGHT:       return DisplayMode::MOTION;
        case DisplayMode::MOTION:      return DisplayMode::TEMPERATURE;
        default:                       return DisplayMode::TEMPERATURE;
    }
}

DisplayMode previousDisplayMode(DisplayMode mode)
{
    switch (mode) {
        case DisplayMode::TEMPERATURE: return DisplayMode::MOTION;
        case DisplayMode::HUMIDITY:    return DisplayMode::TEMPERATURE;
        case DisplayMode::LIGHT:       return DisplayMode::HUMIDITY;
        case DisplayMode::MOTION:      return DisplayMode::LIGHT;
        default:                       return DisplayMode::TEMPERATURE;
    }
}

const char *displayModeName(DisplayMode mode)
{
    switch (mode) {
        case DisplayMode::TEMPERATURE: return "Temperature";
        case DisplayMode::HUMIDITY:    return "Humidity";
        case DisplayMode::LIGHT:       return "Light";
        case DisplayMode::MOTION:      return "Motion";
        default:                       return "Temperature";
    }
}

int displayModeNumber(DisplayMode mode)
{
    switch (mode) {
        case DisplayMode::TEMPERATURE: return 1;
        case DisplayMode::HUMIDITY:    return 2;
        case DisplayMode::LIGHT:       return 3;
        case DisplayMode::MOTION:      return 4;
        default:                       return 1;
    }
}
