#pragma once

void sensorsInit();
int  readDistanceCm();   // -1 = pas d'echo (rien a portee ou capteur absent)
bool readIrDetected();
