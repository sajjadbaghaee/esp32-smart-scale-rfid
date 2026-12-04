#pragma once

namespace ScaleManager
{
void begin();
void service();
void tare(bool clearAccumulatedWeight = true);
void requestTare(bool clearAccumulatedWeight = true);
bool ready();
} // namespace ScaleManager
