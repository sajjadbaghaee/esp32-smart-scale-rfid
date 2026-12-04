#pragma once
#include "MagazineLogic.h"
namespace TelemetryService
{
void queuePing();
void queueAlive();
void queueWeightEvent(MagazineLogic::Event event);
void queueConfiguration();
} // namespace TelemetryService
