#include "triggerbot.hpp"

#include <Windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>

#include "imgui.hpp"
#include "aimbot.hpp"
#include "log.hpp"
#include "math_utils.hpp"
#include "memory_utils.hpp"
#include "offsets.hpp"
#include "options.hpp"

namespace {
	uintptr_t g_triggerTarget = 0;
	bool g_triggerHasTarget = false;
	std::chrono::steady_clock::time_point g_targetAcquiredAt{};
}

void startTriggerbot(game::CSplayerPawn& localPlayer, int ) {
	localPlayer.getPlayerHealth();
	localPlayer.getTeamNum();

	const auto now = std::chrono::steady_clock::now();
	static auto lastLogTime = now - std::chrono::hours(1);
	static auto lastSkipLog = now - std::chrono::hours(1);

	auto clearTarget = [&]() {
		g_triggerHasTarget = false;
		g_triggerTarget = 0;
		TickSharedAutoFire();
	};

	if (localPlayer.playerHealth < 1) {
		clearTarget();
		if (now - lastSkipLog >= std::chrono::seconds(1)) {
			lastSkipLog = now;
			LogRave(std::format("triggerbot skip: local dead hp={}", localPlayer.playerHealth));
		}
		return;
	}

	const int crosshairId = localPlayer.getCrosshairEntityId();
	if (crosshairId <= 0 || crosshairId >= 0x7FFF) {
		clearTarget();
		return;
	}

	const uintptr_t targetPawn = offsets.getEntityByIndex(static_cast<uint32_t>(crosshairId));
	if (targetPawn == 0 || targetPawn == localPlayer.pawn) {
		clearTarget();
		return;
	}

	game::CSplayerPawn target;
	target.pawn = targetPawn;
	target.getPlayerHealth();
	if (target.playerHealth <= 0) {
		clearTarget();
		return;
	}

	target.getTeamNum();
	if (target.teamNum < 2 || target.teamNum > 5 || target.teamNum == localPlayer.teamNum) {
		clearTarget();
		return;
	}

	const Vec3 eyePos = localPlayer.getEyePos();
	float dist3D = 300.f;
	target.getFeetPos();
	if (target.feetValid && localPlayer.eyeValid) {
		const float dx = target.feetPos.x - eyePos.x;
		const float dy = target.feetPos.y - eyePos.y;
		const float dz = (target.feetPos.z + 56.f) - eyePos.z;
		dist3D = std::sqrt(dx * dx + dy * dy + dz * dz);
	}

	const DWORD configuredDelay = static_cast<DWORD>(std::clamp(options::triggerbotDelay, 0, 2000));

	if (!g_triggerHasTarget || g_triggerTarget != targetPawn) {
		g_triggerHasTarget = true;
		g_triggerTarget = targetPawn;
		g_targetAcquiredAt = now;
	}

	TickSharedAutoFire();

	const auto acquiredMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - g_targetAcquiredAt).count();
	const bool delayPassed = (configuredDelay == 0) || (acquiredMs >= static_cast<long long>(configuredDelay));

	if (delayPassed && TrySharedAutoFire(dist3D, configuredDelay)) {
		if (now - lastLogTime >= std::chrono::seconds(1)) {
			lastLogTime = now;
			LogRave(std::format("triggerbot click: id={} team={} hp={} dist={:.0f} delay={}ms",
				crosshairId, target.teamNum, target.playerHealth, dist3D, configuredDelay));
		}
	}
}

void tickTriggerbotClick() {
	TickSharedAutoFire();
}

void releaseTriggerbotClick() {
	ReleaseSharedAutoFire();
}

void releaseAllClicks() {
	ReleaseSharedAutoFire();
}
