#pragma once
#include <cstdint>
#include "datatypes.hpp"
#include "offsets.hpp"


void startTriggerbot(game::CSplayerPawn& localPlayer, int localControllerIdx = 0);
void tickTriggerbotClick();
void releaseTriggerbotClick();
void releaseAllClicks();
