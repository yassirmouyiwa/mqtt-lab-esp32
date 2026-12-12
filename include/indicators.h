#pragma once
#include "alarm.h"

void indicatorsInit();
void indicatorsUpdate(AlarmState state);   // LED + buzzer, a appeler souvent
