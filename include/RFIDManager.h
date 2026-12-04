#pragma once
#include <Arduino.h>
#include "MagazineLogic.h"
namespace RFIDManager {
void begin();
void service(); // Single consumer, RFID task.
MagazineLogic::Scan snapshot();
String statusJson(); // Thread-safe snapshot for authenticated web clients.
}
