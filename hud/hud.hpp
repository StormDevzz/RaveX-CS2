#pragma once
#include <string>
#include <cstdint>
#include "imgui/imgui.hpp"
#include "datatypes.hpp"
#include "offsets.hpp"


void drawFpsHud(int fps);
void drawSessionTimerHud(const std::string& text);



void updateHitMark(game::CSplayerPawn& localPlayerPawn);
void drawHitMark();


void drawWatermark();
