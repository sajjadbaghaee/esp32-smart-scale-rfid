#pragma once
#include <Arduino.h>
struct AppSettings;
namespace SettingsManager
{
bool begin();
void load();
bool saveAll(const AppSettings &source, bool applyRuntime = true);
bool saveString(const char *key, const String &value);
String getString(const char *key, const String &defaultValue = "");
void savePositiveUInt(const char *key, const String &value, uint32_t &target);
void saveFloat(const char *key, const String &value, float &target);
void saveNonNegativeFloat(const char *key, const String &value, float &target);
void saveInt(const char *key, const String &value, int &target);
bool saveUInt(const char *key, uint32_t value);
uint32_t getUInt(const char *key, uint32_t defaultValue = 0);
void factoryReset();
} // namespace SettingsManager
