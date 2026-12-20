#include "movement.hpp"

#include <Windows.h>
#include <chrono>
#include <cmath>

#include "datatypes.hpp"
#include "log.hpp"
#include "memory_utils.hpp"
#include "offsets.hpp"
#include "options.hpp"

namespace {
	constexpr float kStrafeYawThreshold = 0.05f;
	constexpr int kStrafeKeyA = 'A';
	constexpr int kStrafeKeyD = 'D';
	constexpr DWORD kStrafeHoldMs = 60;

	bool s_strafeActive = false;
	int s_strafeKey = 0;
	bool s_strafeHasPrevYaw = false;
	float s_strafePrevYaw = 0.f;
	std::chrono::steady_clock::time_point s_strafeKeyDownAt{};
	bool s_strafeKeyHeld = false;

	static void sendKey(int vk, bool down) {
		INPUT input{};
		input.type = INPUT_KEYBOARD;
		input.ki.wVk = static_cast<WORD>(vk);
		input.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
		SendInput(1, &input, sizeof(INPUT));
	}
}

void startStrafe(uintptr_t localPawn) {
	if (!s_strafeActive) {
		s_strafeActive = true;
		s_strafeHasPrevYaw = false;
		s_strafeKey = 0;
		s_strafeKeyHeld = false;
		LogRave("strafe start");
	}

	if (localPawn == 0 || offsets.fields.flags == 0)
		return;


	Vec2 angles{};
	bool haveAngles = false;
	if (offsets.viewAngle != 0) {
		angles = mem.Read<Vec2>(offsets.viewAngle);
		haveAngles = std::isfinite(angles.x) && std::isfinite(angles.y);
	}
	if (!haveAngles && offsets.fields.eyeAngles != 0) {
		angles = mem.Read<Vec2>(localPawn + offsets.fields.eyeAngles);
		haveAngles = std::isfinite(angles.x) && std::isfinite(angles.y);
	}
	if (!haveAngles)
		return;

	const float yaw = angles.y;
	if (!s_strafeHasPrevYaw) {
		s_strafePrevYaw = yaw;
		s_strafeHasPrevYaw = true;
	}
	float deltaYaw = yaw - s_strafePrevYaw;
	while (deltaYaw > 180.f)
		deltaYaw -= 360.f;
	while (deltaYaw < -180.f)
		deltaYaw += 360.f;
	s_strafePrevYaw = yaw;

	const uint32_t flags = mem.Read<uint32_t>(localPawn + offsets.fields.flags);
	const bool onGround = (flags & 1u) != 0;


	int wantKey = 0;
	if (!onGround) {
		if (deltaYaw > kStrafeYawThreshold)
			wantKey = kStrafeKeyA;
		else if (deltaYaw < -kStrafeYawThreshold)
			wantKey = kStrafeKeyD;
	}

	const auto now = std::chrono::steady_clock::now();

	if (wantKey != 0) {
		if (!s_strafeKeyHeld) {
			s_strafeKeyHeld = true;
			s_strafeKeyDownAt = now;
		}
		if (s_strafeKey != wantKey) {
			if (s_strafeKey != 0)
				sendKey(s_strafeKey, false);
			sendKey(wantKey, true);
			s_strafeKey = wantKey;
		}
	}
	else {
		if (s_strafeKeyHeld && now - s_strafeKeyDownAt >= std::chrono::milliseconds(kStrafeHoldMs)) {
			sendKey(s_strafeKey, false);
			s_strafeKeyHeld = false;
			s_strafeKey = 0;
			s_strafeKeyDownAt = {};
		}
	}

	if (wantKey == 0 && s_strafeKey != 0 && !s_strafeKeyHeld) {
		sendKey(s_strafeKey, false);
		s_strafeKey = 0;
	}
}

void stopStrafe() {
	if (s_strafeKey != 0) {
		sendKey(s_strafeKey, false);
		s_strafeKey = 0;
	}
	if (s_strafeActive) {
		s_strafeActive = false;
		s_strafeHasPrevYaw = false;
		LogRave("strafe stop");
	}
}
