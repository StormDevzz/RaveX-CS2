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

	float NormalizeYaw(float yaw) {
		while (yaw > 180.f) yaw -= 360.f;
		while (yaw < -180.f) yaw += 360.f;
		return yaw;
	}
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

	const Matrix viewMatrix = mem.Read<Matrix>(offsets.viewMatrix);
	target.updateBones(viewMatrix);



	const AimBone desiredBone = static_cast<AimBone>(std::clamp(options::aimBonePriority, 0, 3));
	Vec3 targetPos{};
	Vec2 targetScreen{};
	AimBone pickedBone = AimBone::Head;
	bool haveTargetPoint = PickAimBone(target, desiredBone, targetPos, targetScreen, pickedBone, viewMatrix);
	if (!haveTargetPoint) {
		haveTargetPoint = GetHeadPosition(target, targetPos);
		pickedBone = AimBone::Head;
	}
	if (!haveTargetPoint) {
		target.getFeetPos();
		if (target.feetValid) {
			targetPos = target.feetPos;
			targetPos.z += 56.f;
			haveTargetPoint = true;
			pickedBone = AimBone::Chest;
		}
	}

	if (haveTargetPoint)
		targetPos = PredictHeadPosition(localPlayer.pawn, targetPawn, targetPos);

	const Vec3 eyePos = localPlayer.getEyePos();


	bool aligned = true;
	float dist3D = 300.f;
	if (haveTargetPoint && localPlayer.eyeValid) {
		const float dx = targetPos.x - eyePos.x;
		const float dy = targetPos.y - eyePos.y;
		const float dz = targetPos.z - eyePos.z;
		dist3D = std::sqrt(dx * dx + dy * dy + dz * dz);
	}
	if (menu::bInstantKill && haveTargetPoint && offsets.viewAngle != 0 && localPlayer.eyeValid) {
		float aimPitch = 0.f;
		float aimYaw = 0.f;
		if (ComputeAimAngles(eyePos, targetPos, aimPitch, aimYaw)) {
			ApplyRecoilCompensation(localPlayer.pawn, aimPitch, aimYaw);

			const Vec2 cur = mem.Read<Vec2>(offsets.viewAngle);
			const float cone = ComputeTargetConeDegrees(dist3D, pickedBone) * 1.35f;
			const float angErr = (std::isfinite(cur.x) && std::isfinite(cur.y))
				? std::hypot(aimPitch - cur.x, NormalizeYaw(aimYaw - cur.y))
				: 999.f;
			aligned = (angErr <= cone);

			mem.Write<Vec2>(offsets.viewAngle, Vec2{ aimPitch, aimYaw });
		}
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

	if (aligned && delayPassed && TrySharedAutoFire(dist3D, configuredDelay)) {
		if (now - lastLogTime >= std::chrono::seconds(1)) {
			lastLogTime = now;
			LogRave(std::format("triggerbot click: id={} team={} hp={} dist={:.0f} delay={}ms bone={}",
				crosshairId, target.teamNum, target.playerHealth, dist3D, configuredDelay, static_cast<int>(pickedBone)));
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
