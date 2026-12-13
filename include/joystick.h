#pragma once

enum class JoyEvent { None, Up, Down, Left, Right, Click };

void     joystickInit();
JoyEvent joystickPoll();   // un seul evenement par geste
