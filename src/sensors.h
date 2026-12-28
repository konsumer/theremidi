#pragma once
#include "board.h"

// Starts both sensors and feeds their readings to the engine.
void sensorsBegin(const Params& p, bool& pitchOk, bool& volOk);
void sensorsPoll(Engine& engine);
