#pragma once

enum class DisplayMode {
    TEMPERATURE,
    HUMIDITY,
    LIGHT,
    MOTION
};

DisplayMode nextDisplayMode(DisplayMode mode);
DisplayMode previousDisplayMode(DisplayMode mode);
const char *displayModeName(DisplayMode mode);
int displayModeNumber(DisplayMode mode);
