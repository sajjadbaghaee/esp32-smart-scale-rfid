#pragma once
#include <Arduino.h>
#include "MagazineLogic.h"
namespace MagazineManager {
void begin(int retainedWeight);
void service(); // ScaleTask only
void change(int weight, int difference); // ScaleTask only
void reset(int retainedWeight); // ScaleTask only
MagazineLogic::Event snapshot();
String cardJson(MagazineLogic::Card card);
String statusJson();
}
