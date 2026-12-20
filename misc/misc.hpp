#pragma once

#include <cstdint>
#include <string>

extern int g_miscFPS;

void startMisc();
void startAutoTwerk();
void stopAutoTwerk();
void updateCrouchKeyDetection();



void startBhop(uintptr_t localPawn);
void stopBhop();
void startStrafe(uintptr_t localPawn);
void stopStrafe();


void updateSessionTimer(uintptr_t localPawn, bool alive);
bool isSessionTimerActive();
std::string getSessionTimeString();
