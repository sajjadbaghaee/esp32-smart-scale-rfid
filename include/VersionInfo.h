#pragma once

#include <Arduino.h>

#ifndef SMART_SCALE_BUILD_ID
#define SMART_SCALE_BUILD_ID "local"
#endif

namespace VersionInfo
{
constexpr char FIRMWARE_NAME[] = "Smart Scale";
constexpr char FIRMWARE_VERSION[] = "7.2.4";
constexpr char UI_ASSET_VERSION[] = "7.2.4";
constexpr char BOARD_NAME[] = "DOIT ESP32 DEVKIT V1";
constexpr char BUILD_ID[] = SMART_SCALE_BUILD_ID;

inline String buildTimestamp()
{
    return String(__DATE__) + " " + String(__TIME__);
}

inline String displayVersion()
{
    return String(FIRMWARE_NAME) + " " + String(FIRMWARE_VERSION);
}
} // namespace VersionInfo
