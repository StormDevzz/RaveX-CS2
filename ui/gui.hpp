#pragma once

#include "imgui/imgui.hpp"

extern ImVec2 g_menuPos;
extern ImVec2 g_menuSize;

void guiStart();
void SetupFonts();
void setImguiStyle();


void LoadTabIcons();
void ReleaseTabIcons();