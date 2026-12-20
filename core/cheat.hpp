#pragma once
#include <Windows.h>
#include <string>

void startCheat();


DWORD GetGameProcessId();


HWND GetGameWindowHandle();


bool IsGameWindowForeground();


std::string GetForegroundDebugInfo();


void PlayToggleSound(bool on);
