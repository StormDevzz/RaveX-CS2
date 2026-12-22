#include "hud.hpp"

#include <d3d11.h>
#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <format>
#include <string>
#include <vector>

#include "imgui.hpp"
#include "log.hpp"
#include "math_utils.hpp"
#include "memory_utils.hpp"
#include "offsets.hpp"
#include "options.hpp"
#include "version.hpp"

extern ID3D11ShaderResourceView* g_menuLogoTexture;

namespace {




struct HitMarkTrack {
	uintptr_t pawn = 0;
	int health = 0;
	bool valid = false;
};
constexpr size_t kMaxHitTrack = 64;
HitMarkTrack g_hitTrack[kMaxHitTrack]{};

struct HitMarkEvent {
	std::chrono::steady_clock::time_point time{};
	int type = 0;
	bool knife = false;
};
std::vector<HitMarkEvent> g_hitEvents;

uintptr_t g_hitLocalPawn = 0;
int g_hitLastShotsFired = -1;
bool g_hitHaveShot = false;
std::chrono::steady_clock::time_point g_hitLastShotTime{};
std::chrono::steady_clock::time_point g_hitLastScan = std::chrono::steady_clock::now() - std::chrono::hours(1);

ImDrawList* BgDrawList() {
	return ImGui::GetBackgroundDrawList();
}

ImVec2 HudAnchor(int corner, float w, float h) {
	switch (corner) {
	case 1: return ImVec2(offsets.windowWidth - w - 20.f, 20.f);
	case 2: return ImVec2(20.f, offsets.windowHeight - h - 20.f);
	case 3: return ImVec2(offsets.windowWidth - w - 20.f, offsets.windowHeight - h - 20.f);
	default: return ImVec2(20.f, 20.f);
	}
}

}

void updateHitMark(game::CSplayerPawn& localPlayerPawn) {
	if (localPlayerPawn.pawn == 0)
		return;
	const auto now = std::chrono::steady_clock::now();
	const auto& f = offsets.fields;

	if (g_hitLocalPawn != localPlayerPawn.pawn) {
		g_hitLocalPawn = localPlayerPawn.pawn;
		g_hitLastShotsFired = -1;
		g_hitHaveShot = false;
		for (HitMarkTrack& t : g_hitTrack)
			t = HitMarkTrack{};
	}


	if (f.aimPunchShotsFired != 0) {
		const int shots = mem.Read<int>(localPlayerPawn.pawn + f.aimPunchShotsFired);
		if (g_hitLastShotsFired >= 0 && shots > g_hitLastShotsFired) {
			g_hitHaveShot = true;
			g_hitLastShotTime = now;
		}
		g_hitLastShotsFired = shots;
	}
	if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 || (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0) {
		g_hitHaveShot = true;
		g_hitLastShotTime = now;
	}


	if (now - g_hitLastScan < std::chrono::milliseconds(20))
		return;
	g_hitLastScan = now;

	const bool recentShot = g_hitHaveShot && now - g_hitLastShotTime <= std::chrono::milliseconds(1000);
	const int localTeam = localPlayerPawn.teamNum;
	bool localKnife = false;
	if (offsets.fields.weaponServices != 0 && offsets.fields.activeWeapon != 0 && offsets.fields.entityIdentity != 0 && offsets.fields.designerName != 0) {
		const uintptr_t ws = mem.Read<uintptr_t>(localPlayerPawn.pawn + offsets.fields.weaponServices);
		if (ws != 0) {
			const uint32_t handle = mem.Read<uint32_t>(ws + offsets.fields.activeWeapon);
			const uintptr_t weapon = offsets.getEntityByIndex(handle);
			if (weapon != 0) {
				const uintptr_t ident = mem.Read<uintptr_t>(weapon + offsets.fields.entityIdentity);
				if (ident != 0) {
					const uintptr_t namePtr = mem.Read<uintptr_t>(ident + offsets.fields.designerName);
					if (namePtr != 0) {
						char name[64]{};
						if (mem.ReadRaw(namePtr, name, sizeof(name) - 1)) {
							name[sizeof(name) - 1] = '\0';
							std::string lower = name;
							std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
							localKnife = lower.find("knife") != std::string::npos || lower.find("bayonet") != std::string::npos;
						}
					}
				}
			}
		}
	}
	bool seen[kMaxHitTrack]{};

	constexpr int kMaxEntities = 64;
	for (short i = 1; i < kMaxEntities; ++i) {
		game::CSplayerController controller;
		controller.num = i;
		if (controller.getController() == 0)
			continue;
		const uint32_t pawnHandle = static_cast<uint32_t>(controller.get_CSPlayerPawn());
		if (pawnHandle == 0 || pawnHandle == 0xFFFFFFFF)
			continue;
		game::CSplayerPawn pawn;
		pawn.value = pawnHandle;
		if (pawn.getPawn() == 0 || pawn.pawn == localPlayerPawn.pawn)
			continue;
		const int team = pawn.getTeamNum();
		if (team < 2 || team > 5 || team == localTeam)
			continue;
		const int health = pawn.getPlayerHealth();

		size_t slot = kMaxHitTrack;
		for (size_t s = 0; s < kMaxHitTrack; ++s) {
			if (g_hitTrack[s].valid && g_hitTrack[s].pawn == pawn.pawn) {
				slot = s;
				break;
			}
		}
		if (slot == kMaxHitTrack) {
			for (size_t s = 0; s < kMaxHitTrack; ++s) {
				if (!g_hitTrack[s].valid) {
					slot = s;
					break;
				}
			}
			if (slot == kMaxHitTrack)
				continue;
			g_hitTrack[slot] = HitMarkTrack{ pawn.pawn, health, true };
			seen[slot] = true;
			continue;
		}

		seen[slot] = true;
		HitMarkTrack& track = g_hitTrack[slot];
		const int prevHealth = track.health;
		if (health < prevHealth && health >= 0) {
			const bool kill = health <= 0;
			bool headshot = false;
			if (kill && f.killedByHeadshot != 0)
				headshot = mem.Read<unsigned char>(pawn.pawn + f.killedByHeadshot) != 0;
			else if (prevHealth - health >= 30)
				headshot = true;
			if (recentShot && menu::bEnableHitMark) {
				const int type = kill ? 2 : (headshot ? 1 : 0);
				g_hitEvents.push_back(HitMarkEvent{ now, type, localKnife });
				if (g_hitEvents.size() > 16)
					g_hitEvents.erase(g_hitEvents.begin());
				LogRave(std::format("hitmark: pawn=0x{:X} dmg={} hp={} head={} kill={}",
					pawn.pawn, prevHealth - health, health, headshot ? 1 : 0, kill ? 1 : 0));
			}
		}
		track.health = health;
	}

	for (size_t s = 0; s < kMaxHitTrack; ++s) {
		if (g_hitTrack[s].valid && !seen[s])
			g_hitTrack[s].valid = false;
	}
}

void drawWatermark() {
	const float logoSize = 20.f;
	bool hasLogo = (g_menuLogoTexture != nullptr);

	ImFont* font = ImGui::GetFont();
	const char* versionText = "RaveX v" RAVEX_VERSION;
	const ImVec2 textSize = font->CalcTextSizeA(14.f, FLT_MAX, 0.f, versionText);

	float boxW = (hasLogo ? logoSize + 10.f : 8.f) + textSize.x + 16.f;
	float boxH = std::max(logoSize, textSize.y) + 10.f;

	const ImVec2 anchor = HudAnchor(options::hudWatermarkPos, boxW, boxH);
	const float cx = anchor.x;
	const float cy = anchor.y + 4.f;

	const float logoX = cx + 6.f;
	const float textX = hasLogo ? cx + 6.f + logoSize + 10.f : cx + 8.f;

	ImDrawList* drawList = ImGui::GetBackgroundDrawList();

	ImVec2 boxMin(cx, cy - 4.f);
	ImVec2 boxMax(cx + boxW, cy - 4.f + boxH);
	drawList->AddRectFilled(boxMin, boxMax, IM_COL32(15, 17, 23, 200), 6.f);
	drawList->AddRect(boxMin, boxMax, IM_COL32(255, 140, 0, 220), 6.f, 0x0F, 1.5f);

	const float logoY = boxMin.y + (boxH - logoSize) * 0.5f;
	const float textY = boxMin.y + (boxH - textSize.y) * 0.5f;

	if (hasLogo) {
		drawList->AddImage(reinterpret_cast<ImTextureID>(g_menuLogoTexture),
			ImVec2(logoX, logoY),
			ImVec2(logoX + logoSize, logoY + logoSize),
			ImVec2(0.f, 0.f), ImVec2(1.f, 1.f), IM_COL32(255, 255, 255, 255));
	}

	drawList->AddText(font, 14.f, ImVec2(textX + 1.f, textY + 1.f), IM_COL32(0, 0, 0, 200), versionText);
	drawList->AddText(font, 14.f, ImVec2(textX, textY), IM_COL32(255, 140, 0, 255), versionText);
}

void drawHitMark() {
	if (g_hitEvents.empty())
		return;
	const auto now = std::chrono::steady_clock::now();
	const float cx = offsets.windowWidth * 0.5f;
	const float cy = offsets.windowHeight * 0.5f;
	ImDrawList* drawList = ImGui::GetBackgroundDrawList();
	const ImVec4 base = options::hitMarkColor;
	constexpr float kDurationMs = 450.f;

	for (size_t i = 0; i < g_hitEvents.size(); ) {
		const float elapsed = std::chrono::duration<float, std::milli>(now - g_hitEvents[i].time).count();
		if (elapsed >= kDurationMs) {
			g_hitEvents[i] = g_hitEvents.back();
			g_hitEvents.pop_back();
			continue;
		}
		const float t = std::clamp(elapsed / kDurationMs, 0.f, 1.f);
		const float fade = 1.f - t;
		ImVec4 col = base;
		float radius = 14.f + 10.f * t;
		float thickness = 2.6f;
		if (g_hitEvents[i].knife) {
			const float slashLen = 18.f + 16.f * t;
			const float alpha = std::clamp(fade, 0.f, 1.f);
			const ImVec4 slashCol = (g_hitEvents[i].type == 2)
				? ImVec4(1.f, 0.25f, 0.45f, alpha)
				: ImVec4(0.20f, 1.f, 0.85f, alpha);
			const ImVec4 glowCol(slashCol.x, slashCol.y, slashCol.z, alpha * 0.35f);
			const ImU32 uSlash = ImGui::ColorConvertFloat4ToU32(slashCol);
			const ImU32 uGlow = ImGui::ColorConvertFloat4ToU32(glowCol);
			const ImU32 uCore = IM_COL32(255, 255, 255, static_cast<int>(alpha * 230.f));

			drawList->AddLine(ImVec2(cx - slashLen, cy - slashLen * 0.65f), ImVec2(cx + slashLen, cy + slashLen * 0.65f), uGlow, 7.f);
			drawList->AddLine(ImVec2(cx - slashLen, cy - slashLen * 0.65f), ImVec2(cx + slashLen, cy + slashLen * 0.65f), uSlash, 3.2f);
			drawList->AddLine(ImVec2(cx - slashLen * 0.85f, cy + slashLen * 0.55f), ImVec2(cx + slashLen * 0.85f, cy - slashLen * 0.55f), uGlow, 5.5f);
			drawList->AddLine(ImVec2(cx - slashLen * 0.85f, cy + slashLen * 0.55f), ImVec2(cx + slashLen * 0.85f, cy - slashLen * 0.55f), uSlash, 2.4f);

			const float d = 7.f + 10.f * t;
			drawList->AddQuad(
				ImVec2(cx, cy - d),
				ImVec2(cx + d, cy),
				ImVec2(cx, cy + d),
				ImVec2(cx - d, cy),
				uCore, 1.8f);
			if (g_hitEvents[i].type == 2)
				drawList->AddCircle(ImVec2(cx, cy), slashLen * 0.9f, uSlash, 28, 2.2f);
			++i;
			continue;
		}
		else if (g_hitEvents[i].type == 1) {
			col = ImVec4(1.f, 0.55f, 0.1f, 1.f);
			radius += 3.f;
			thickness = 3.0f;
		}
		else if (g_hitEvents[i].type == 2) {
			col = ImVec4(1.f, 0.15f, 0.15f, 1.f);
			radius += 5.f;
			thickness = 3.4f;
		}
		col.w = std::clamp(col.w * fade, 0.f, 1.f);
		const ImU32 color = ImGui::ColorConvertFloat4ToU32(col);
		const float inner = 4.f;
		for (int sx = -1; sx <= 1; sx += 2) {
			for (int sy = -1; sy <= 1; sy += 2) {
				drawList->AddLine(ImVec2(cx + sx * inner, cy + sy * inner),
					ImVec2(cx + sx * radius, cy + sy * radius), color, thickness);
			}
		}
		if (g_hitEvents[i].type == 2)
			drawList->AddCircle(ImVec2(cx, cy), radius * 0.85f, color, 24, 2.f);
		++i;
	}
}

void drawSessionTimerHud(const std::string& text) {
	if (text.empty())
		return;


	const float fontSize = 18.f;
	const float labelSize = 12.f;
	const float padX = 10.f;
	const float padY = 6.f;
	const float gap = 6.f;

	const char* label = "SESSION";
	ImFont* font = ImGui::GetFont();
	const ImVec2 labelExtent = font->CalcTextSizeA(labelSize, FLT_MAX, 0.f, label);
	const ImVec2 timeExtent = font->CalcTextSizeA(fontSize, FLT_MAX, 0.f, text.c_str());

	const float textWidth = labelExtent.x + gap + timeExtent.x;
	const float width = padX * 2.f + textWidth;
	const float height = padY * 2.f + std::max(labelExtent.y, timeExtent.y);

	const ImVec2 pos = HudAnchor(options::hudSessionTimerPos, width, height);
	const ImVec2 end(pos.x + width, pos.y + height);
	ImDrawList* drawList = BgDrawList();

	drawList->AddRectFilled(pos, end, ImColor(0, 0, 0, 96), 3.f);


	const float textStartX = pos.x + padX;
	const ImVec2 labelPos(textStartX, pos.y + (height - labelExtent.y) * 0.5f);
	const ImVec2 timePos(textStartX + labelExtent.x + gap, pos.y + (height - timeExtent.y) * 0.5f);
	const ImU32 shadow = ImColor(0, 0, 0, 170);
	drawList->AddText(font, labelSize, ImVec2(labelPos.x + 1.f, labelPos.y + 1.f), shadow, label);
	drawList->AddText(font, labelSize, labelPos, ImColor(255, 255, 255, 180), label);
	drawList->AddText(font, fontSize, ImVec2(timePos.x + 1.f, timePos.y + 1.f), shadow, text.c_str());
	drawList->AddText(font, fontSize, timePos, ImColor(255, 255, 255, 245), text.c_str());
}

void drawFpsHud(int fps) {
	if (fps <= 0)
		return;


	const float fontSize = 18.f;
	const float labelSize = 12.f;
	const float padX = 10.f;
	const float padY = 6.f;
	const float gap = 6.f;

	const char* label = "FPS";
	char value[16]{};
	std::snprintf(value, sizeof(value), "%d", fps);

	ImFont* font = ImGui::GetFont();
	const ImVec2 labelExtent = font->CalcTextSizeA(labelSize, FLT_MAX, 0.f, label);
	const ImVec2 valueExtent = font->CalcTextSizeA(fontSize, FLT_MAX, 0.f, value);

	const float textWidth = labelExtent.x + gap + valueExtent.x;
	const float width = padX * 2.f + textWidth;
	const float height = padY * 2.f + std::max(labelExtent.y, valueExtent.y);

	const ImVec2 pos = HudAnchor(options::hudFpsPos, width, height);
	const ImVec2 end(pos.x + width, pos.y + height);
	ImDrawList* drawList = BgDrawList();

	drawList->AddRectFilled(pos, end, ImColor(0, 0, 0, 96), 3.f);

	const float textStartX = pos.x + padX;
	const ImVec2 labelPos(textStartX, pos.y + (height - labelExtent.y) * 0.5f);
	const ImVec2 valuePos(textStartX + labelExtent.x + gap, pos.y + (height - valueExtent.y) * 0.5f);
	const ImU32 shadow = ImColor(0, 0, 0, 170);
	drawList->AddText(font, labelSize, ImVec2(labelPos.x + 1.f, labelPos.y + 1.f), shadow, label);
	drawList->AddText(font, labelSize, labelPos, ImColor(255, 255, 255, 180), label);
	drawList->AddText(font, fontSize, ImVec2(valuePos.x + 1.f, valuePos.y + 1.f), shadow, value);
	drawList->AddText(font, fontSize, valuePos, ImColor(255, 255, 255, 245), value);
}
