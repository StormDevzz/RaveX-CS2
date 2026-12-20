#include "aimbot.hpp"

#include <Windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <vector>

#include "imgui.hpp"
#include "log.hpp"
#include "math_utils.hpp"
#include "memory_utils.hpp"
#include "offsets.hpp"
#include "options.hpp"

namespace {
	constexpr float kRadToDeg = 57.29577951308232f;
	constexpr float kMaxPitch = 89.0f;
	constexpr DWORD kAimClickHoldMs = 12;
	constexpr float kTargetLeadSeconds = 0.008f;

	static uintptr_t g_lockedTarget = 0;
	static bool g_lockActive = false;
	static auto g_lockStartTime = std::chrono::steady_clock::now();
	static constexpr std::chrono::milliseconds kLockMaxMs{ 3000 };


	bool g_sharedClickHeld = false;
	std::chrono::steady_clock::time_point g_sharedClickDownTime{};
	std::chrono::steady_clock::time_point g_sharedLastFireTime{};
	uintptr_t g_aimEngagePawn = 0;
	std::chrono::steady_clock::time_point g_aimEngageTime{};

	void SendLeftButton(bool down) {
		INPUT input{};
		input.type = INPUT_MOUSE;
		input.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
		input.mi.mouseData = 0;
		input.mi.time = 0;
		input.mi.dwExtraInfo = 0;
		SendInput(1, &input, sizeof(INPUT));
	}

	void ReleaseAimClick() {
		if (!g_sharedClickHeld)
			return;
		g_sharedClickHeld = false;
		SendLeftButton(false);
	}

	float NormalizeYaw(float yaw) {
		while (yaw > 180.f)
			yaw -= 360.f;
		while (yaw < -180.f)
			yaw += 360.f;
		return yaw;
	}

	float Dist3D(const Vec3& a, const Vec3& b) {
		const float dx = a.x - b.x;
		const float dy = a.y - b.y;
		const float dz = a.z - b.z;
		return std::sqrt(dx * dx + dy * dy + dz * dz);
	}
}

float EstimateHitChance(float , AimBone ) {
	return 100.f;
}

bool GetHeadPosition(const game::CSplayerPawn& pawn, Vec3& outHead) {
	if (pawn.BonePosList.size() <= static_cast<size_t>(BONEINDEX::head))
		return false;
	const Vec3& pos = pawn.BonePosList[static_cast<size_t>(BONEINDEX::head)].Pos;
	if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z))
		return false;
	if (pos.x == 0.f && pos.y == 0.f && pos.z == 0.f)
		return false;



	Vec3 center = pos;
	if (pawn.BonePosList.size() > static_cast<size_t>(BONEINDEX::neck_0)) {
		const Vec3& neck = pawn.BonePosList[static_cast<size_t>(BONEINDEX::neck_0)].Pos;
		if (std::isfinite(neck.x) && std::isfinite(neck.y) && std::isfinite(neck.z) &&
			(neck.x != 0.f || neck.y != 0.f || neck.z != 0.f)) {
			const float dx = pos.x - neck.x;
			const float dy = pos.y - neck.y;
			const float dz = pos.z - neck.z;
			const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
			if (len > 1.f && len < 18.f) {
				center.x = pos.x * 0.90f + neck.x * 0.10f;
				center.y = pos.y * 0.90f + neck.y * 0.10f;
				center.z = pos.z * 0.90f + neck.z * 0.10f;
			}
		}
	}
	outHead = center;
	return true;
}

Vec3 PredictHeadPosition(uintptr_t , uintptr_t targetPawn, const Vec3& headPos) {
	const uintptr_t velOff = offsets.fields.absVelocity;
	if (velOff == 0 || targetPawn == 0)
		return headPos;



	Vec3 targetVel{};
	if (!mem.TryRead<Vec3>(targetPawn + velOff, targetVel) ||
		!std::isfinite(targetVel.x) || !std::isfinite(targetVel.y) || !std::isfinite(targetVel.z))
		return headPos;

	const float speed = std::sqrt(targetVel.x * targetVel.x + targetVel.y * targetVel.y + targetVel.z * targetVel.z);
	if (speed < 15.f || speed > 600.f)
		return headPos;

	float lx = targetVel.x * kTargetLeadSeconds;
	float ly = targetVel.y * kTargetLeadSeconds;
	float lz = targetVel.z * kTargetLeadSeconds;
	const float leadLen = std::sqrt(lx * lx + ly * ly + lz * lz);
	if (leadLen > 4.5f) {
		const float k = 4.5f / leadLen;
		lx *= k; ly *= k; lz *= k;
	}
	return Vec3{ headPos.x + lx, headPos.y + ly, headPos.z + lz };
}

float ComputeHeadConeDegrees(float distance3D) {
	const float d = std::max(distance3D, 30.f);
	const float deg = std::atan2(4.2f, d) * kRadToDeg;
	return std::clamp(deg, 0.25f, 2.8f);
}

float ComputeTargetConeDegrees(float distance3D, AimBone bone) {
	const float d = std::max(distance3D, 30.f);
	float worldRadius = 4.2f;
	if (bone == AimBone::Neck)
		worldRadius = 5.5f;
	else if (bone == AimBone::Chest)
		worldRadius = 10.5f;
	const float deg = std::atan2(worldRadius, d) * kRadToDeg;
	return std::clamp(deg, 0.30f, bone == AimBone::Chest ? 6.0f : 3.2f);
}

bool TrySharedAutoFire(float distance3D, DWORD minDelayMs) {
	const auto now = std::chrono::steady_clock::now();
	if (g_sharedClickHeld && now - g_sharedClickDownTime >= std::chrono::milliseconds(kAimClickHoldMs))
		ReleaseAimClick();

	const bool userHoldingFire = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
	if (g_sharedClickHeld || userHoldingFire)
		return false;


	DWORD cadenceMs = 45;
	if (distance3D > 850.f)
		cadenceMs = 125;
	else if (distance3D > 400.f)
		cadenceMs = 85;
	const DWORD effectiveInterval = std::max(cadenceMs, minDelayMs);

	const auto sinceLastMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - g_sharedLastFireTime).count();
	if (sinceLastMs < static_cast<long long>(effectiveInterval))
		return false;

	g_sharedLastFireTime = now;
	g_sharedClickHeld = true;
	g_sharedClickDownTime = now;
	SendLeftButton(true);
	return true;
}

void TickSharedAutoFire() {
	if (!g_sharedClickHeld)
		return;
	const auto now = std::chrono::steady_clock::now();
	if (now - g_sharedClickDownTime >= std::chrono::milliseconds(kAimClickHoldMs))
		ReleaseAimClick();
}

void ReleaseSharedAutoFire() {
	ReleaseAimClick();
}

bool CanSeeTarget(const Vec3& eyePos, const Vec3& targetPos, uintptr_t targetPawn, int localControllerIdx) {
	if (targetPawn == 0)
		return false;

	const Vec3 dir = targetPos - eyePos;
	const float dist = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
	if (dist > static_cast<float>(options::aimMaxDistance))
		return false;

	const Matrix viewMatrix = mem.Read<Matrix>(offsets.viewMatrix);
	Vec2 screen{};
	if (!WorldToScreen(targetPos, screen, viewMatrix.VMatrix))
		return false;
	if (!IsOnScreen(screen, 0.f))
		return false;

	const auto& f = offsets.fields;
	if (f.spottedState != 0 && f.spottedByMask != 0) {
		const uint64_t spotted = mem.Read<uint64_t>(targetPawn + f.spottedState + f.spottedByMask);
		if (localControllerIdx >= 1 && localControllerIdx <= 64)
			return (spotted & (1ULL << (localControllerIdx - 1))) != 0;
		return spotted != 0;
	}

	return false;
}


bool ComputeAimAngles(const Vec3& eyePos, const Vec3& targetPos, float& outPitch, float& outYaw) {
	const float dx = targetPos.x - eyePos.x;
	const float dy = targetPos.y - eyePos.y;
	const float dz = targetPos.z - eyePos.z;
	if (!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(dz))
		return false;
	const float horizDist = std::sqrt(dx * dx + dy * dy);
	if (horizDist <= 0.0001f && std::fabs(dz) <= 0.0001f)
		return false;
	outYaw = NormalizeYaw(std::atan2(dy, dx) * kRadToDeg);
	outPitch = std::clamp(-std::atan2(dz, horizDist) * kRadToDeg, -kMaxPitch, kMaxPitch);
	return std::isfinite(outPitch) && std::isfinite(outYaw);
}


void ApplyRecoilCompensation(uintptr_t localPawn, float& pitch, float& yaw) {
	const auto& f = offsets.fields;
	if (localPawn == 0 || f.aimPunchServices == 0 || f.aimPunchShotsFired == 0)
		return;
	const int shotsFired = mem.Read<int>(localPawn + f.aimPunchShotsFired);
	unsigned char isScoped = 0;
	if (f.aimPunchIsScoped != 0)
		isScoped = mem.Read<unsigned char>(localPawn + f.aimPunchIsScoped);
	if (shotsFired < 1 || isScoped)
		return;

	const uintptr_t services = mem.Read<uintptr_t>(localPawn + f.aimPunchServices);
	if (services == 0)
		return;
	Vec3 pred{};
	Vec3 unpr{};
	if (f.aimPunchPredictable != 0)
		pred = mem.Read<Vec3>(services + f.aimPunchPredictable);
	if (f.aimPunchUnpredictable != 0)
		unpr = mem.Read<Vec3>(services + f.aimPunchUnpredictable);
	const float punchPitch = (unpr.x + pred.x) * 2.f;
	const float punchYaw = (unpr.y + pred.y) * 2.f;
	if (!std::isfinite(punchPitch) || !std::isfinite(punchYaw))
		return;
	pitch = std::clamp(pitch - punchPitch, -kMaxPitch, kMaxPitch);
	yaw = NormalizeYaw(yaw - punchYaw);
}

bool PickAimBone(const game::CSplayerPawn& pawn, AimBone priority, Vec3& outBonePos, Vec2& outScreenPos, AimBone& outPickedBone, const Matrix& viewMatrix) {
	auto readBone = [&](int boneIdx, bool isHead, Vec3& outPos, Vec2& outScr) -> bool {
		if (isHead) {
			if (!GetHeadPosition(pawn, outPos))
				return false;
		}
		else {
			if (pawn.BonePosList.size() <= static_cast<size_t>(boneIdx))
				return false;
			outPos = pawn.BonePosList[static_cast<size_t>(boneIdx)].Pos;
			if (!std::isfinite(outPos.x) || !std::isfinite(outPos.y) || !std::isfinite(outPos.z))
				return false;
			if (outPos.x == 0.f && outPos.y == 0.f && outPos.z == 0.f)
				return false;
		}
		if (!WorldToScreen(outPos, outScr, viewMatrix.VMatrix))
			return false;
		return std::isfinite(outScr.x) && std::isfinite(outScr.y);
	};

	auto readChestCenter = [&](Vec3& outPos, Vec2& outScr) -> bool {
		Vec3 posSpine1{};
		Vec3 posSpine2{};
		Vec2 scrSpine1{};
		Vec2 scrSpine2{};
		const bool ok1 = readBone(BONEINDEX::spine_1, false, posSpine1, scrSpine1);
		const bool ok2 = readBone(BONEINDEX::spine_2, false, posSpine2, scrSpine2);
		if (ok1 && ok2) {
			outPos = Vec3{ (posSpine1.x + posSpine2.x) * 0.5f, (posSpine1.y + posSpine2.y) * 0.5f, (posSpine1.z + posSpine2.z) * 0.5f };
			return WorldToScreen(outPos, outScr, viewMatrix.VMatrix) && std::isfinite(outScr.x) && std::isfinite(outScr.y);
		}
		if (ok1) { outPos = posSpine1; outScr = scrSpine1; return true; }
		if (ok2) { outPos = posSpine2; outScr = scrSpine2; return true; }
		return false;
	};

	if (priority == AimBone::Head) {
		if (readBone(BONEINDEX::head, true, outBonePos, outScreenPos)) { outPickedBone = AimBone::Head; return true; }
		if (readBone(BONEINDEX::neck_0, false, outBonePos, outScreenPos)) { outPickedBone = AimBone::Neck; return true; }
		return false;
	}
	if (priority == AimBone::Neck) {
		if (readBone(BONEINDEX::neck_0, false, outBonePos, outScreenPos)) { outPickedBone = AimBone::Neck; return true; }
		if (readBone(BONEINDEX::head, true, outBonePos, outScreenPos)) { outPickedBone = AimBone::Head; return true; }
		return false;
	}
	if (priority == AimBone::Chest) {
		if (readChestCenter(outBonePos, outScreenPos)) { outPickedBone = AimBone::Chest; return true; }
		if (readBone(BONEINDEX::head, true, outBonePos, outScreenPos)) { outPickedBone = AimBone::Head; return true; }
		return false;
	}


	struct CandidateBone {
		Vec3 pos{};
		Vec2 scr{};
		AimBone type = AimBone::Head;
		float score = 1e30f;
	};
	CandidateBone best{};
	bool found = false;

	auto consider = [&](const Vec3& pos, const Vec2& scr, AimBone type, float weight) {
		const float sc = getDistanceToCenter(scr) * weight;
		if (!found || sc < best.score) {
			best = CandidateBone{ pos, scr, type, sc };
			found = true;
		}
	};

	Vec3 p{};
	Vec2 s{};
	if (readBone(BONEINDEX::head, true, p, s))
		consider(p, s, AimBone::Head, 0.85f);
	if (readBone(BONEINDEX::neck_0, false, p, s))
		consider(p, s, AimBone::Neck, 0.95f);
	if (readChestCenter(p, s))
		consider(p, s, AimBone::Chest, 1.00f);

	if (!found)
		return false;
	outBonePos = best.pos;
	outScreenPos = best.scr;
	outPickedBone = best.type;
	return true;
}

void startAimbot(game::CSplayerPawn& localPlayerPawn, const Matrix& viewMatrix, int localControllerIdx) {
	if (localPlayerPawn.pawn == 0)
		return;

	if (offsets.viewAngle == 0)
		return;

	const bool canAct = !menu::IsMenuActive();
	if (!canAct) {
		g_lockedTarget = 0;
		g_lockActive = false;
		g_aimEngagePawn = 0;
		ReleaseAimClick();
		return;
	}

	const Vec3 eyePos = localPlayerPawn.getEyePos();
	if (!localPlayerPawn.eyeValid)
		return;
	if (!std::isfinite(eyePos.x) || !std::isfinite(eyePos.y) || !std::isfinite(eyePos.z))
		return;

	Vec2 current = mem.Read<Vec2>(offsets.viewAngle);
	const bool currentValid = std::isfinite(current.x) && std::isfinite(current.y) &&
		current.x >= -90.f && current.x <= 90.f && std::fabs(current.y) <= 360.f;
	if (!currentValid)
		current = Vec2{ 0.f, 0.f };

	const Vec2 crosshair{ offsets.windowWidth * 0.5f, offsets.windowHeight * 0.5f };

	const float baseFOV = options::radiusFOV;


	uintptr_t crosshairPawn = 0;
	const int crosshairId = localPlayerPawn.getCrosshairEntityId();
	if (crosshairId > 0 && crosshairId < 0x7FFF)
		crosshairPawn = offsets.getEntityByIndex(static_cast<uint32_t>(crosshairId));

	std::vector<AimTarget> candidates;
	candidates.reserve(64);

	constexpr int kMaxEntities = 64;
	for (short i = 1; i < kMaxEntities; ++i) {
		game::CSplayerController entityController;
		entityController.num = i;
		if (entityController.getController() == 0)
			continue;

		game::CSplayerPawn tempPawn{};
		tempPawn.value = entityController.get_CSPlayerPawn();
		tempPawn.pawn = 0;
		if (tempPawn.getPawn() == 0)
			continue;
		if (tempPawn.pawn == localPlayerPawn.pawn)
			continue;

		tempPawn.getPlayerHealth();
		if (tempPawn.playerHealth <= 0)
			continue;

		tempPawn.getTeamNum();
		if (tempPawn.teamNum < 2 || tempPawn.teamNum > 5)
			continue;
		if (tempPawn.teamNum == localPlayerPawn.teamNum)
			continue;

		tempPawn.updateBones(viewMatrix);

		const AimBone desiredBone = static_cast<AimBone>(std::clamp(options::aimBonePriority, 0, 3));
		Vec3 bonePos{};
		Vec2 boneScreen{};
		AimBone pickedBone = AimBone::Head;
		if (!PickAimBone(tempPawn, desiredBone, bonePos, boneScreen, pickedBone, viewMatrix))
			continue;



		const bool underCrosshair = (crosshairPawn != 0 && tempPawn.pawn == crosshairPawn);
		if (menu::bAimbotVisibleCheck && !underCrosshair && !CanSeeTarget(eyePos, bonePos, tempPawn.pawn, localControllerIdx))
			continue;

		const float dist3D = Dist3D(eyePos, bonePos);
		if (dist3D > static_cast<float>(options::aimMaxDistance))
			continue;

		const float screenDist = getDistanceToCenter(boneScreen);


		float fov = baseFOV;
		if (menu::aimDynamicFOV && options::aimMaxFOVDistance > options::aimMinFOVDistance) {
			const float t = std::clamp((dist3D - options::aimMinFOVDistance) / (options::aimMaxFOVDistance - options::aimMinFOVDistance), 0.f, 1.f);
			fov = baseFOV * (1.f - 0.35f * t);
		}

		if (screenDist > fov)
			continue;

		AimTarget target;
		target.pawn = tempPawn.pawn;
		target.controller = entityController.controller;
		target.bonePos = bonePos;
		target.screenPos = boneScreen;
		target.distance = dist3D;
		target.screenDistance = screenDist;
		target.teamNum = tempPawn.teamNum;
		target.health = tempPawn.playerHealth;
		target.visible = true;
		target.bone = pickedBone;
		candidates.push_back(std::move(target));
	}

	if (candidates.empty()) {
		g_lockedTarget = 0;
		g_lockActive = false;
		g_aimEngagePawn = 0;
		ReleaseAimClick();
		return;
	}

	AimTarget best{};
	float bestScore = 1e30f;
	for (const auto& c : candidates) {
		const float screenWeight = c.screenDistance / std::max(baseFOV, 1.f);
		const float distWeight = c.distance / 1000.f;
		const float score = screenWeight * 2.f + distWeight;
		if (score < bestScore) {
			bestScore = score;
			best = c;
		}
	}

	if (menu::bAimbotTargetLock) {
		const auto now = std::chrono::steady_clock::now();
		if (g_lockActive && g_lockedTarget == best.pawn) {
			bool stillValid = false;
			for (const auto& c : candidates) {
				if (c.pawn == best.pawn) {
					stillValid = true;
					break;
				}
			}
			if (stillValid && now - g_lockStartTime < kLockMaxMs) {
				for (const auto& c : candidates) {
					if (c.pawn == g_lockedTarget) {
						best = c;
						break;
					}
				}
			}
			else {
				g_lockActive = false;
				g_lockedTarget = 0;
			}
		}
		if (!g_lockActive) {
			g_lockedTarget = best.pawn;
			g_lockActive = true;
			g_lockStartTime = std::chrono::steady_clock::now();
			LogRave(std::format("aimbot: lock target pawn=0x{:X} bone=head dist={:.1f} screenDist={:.1f}",
				best.pawn, best.distance, best.screenDistance));
		}
	}

	const auto now = std::chrono::steady_clock::now();
	if (g_aimEngagePawn != best.pawn) {
		g_aimEngagePawn = best.pawn;
		g_aimEngageTime = now;
	}


	const Vec3 targetPos = PredictHeadPosition(localPlayerPawn.pawn, best.pawn, best.bonePos);
	float targetPitch = 0.f;
	float targetYaw = 0.f;
	if (!ComputeAimAngles(eyePos, targetPos, targetPitch, targetYaw))
		return;


	ApplyRecoilCompensation(localPlayerPawn.pawn, targetPitch, targetYaw);

	const float yawDelta = NormalizeYaw(targetYaw - current.y);
	const float pitchDelta = targetPitch - current.x;
	const float angularErr = std::hypot(pitchDelta, yawDelta);


	const float smooth = std::max(options::smoothness, 1.0f);
	float stepPitch = pitchDelta;
	float stepYaw = yawDelta;
	if (smooth > 1.05f) {
		if (options::aimDeadzone > 0.f && best.screenDistance <= options::aimDeadzone) {
			stepPitch = 0.f;
			stepYaw = 0.f;
		}
		else {
			stepPitch /= smooth;
			stepYaw /= smooth;
		}
	}

	const Vec2 out{
		std::clamp(current.x + stepPitch, -kMaxPitch, kMaxPitch),
		NormalizeYaw(current.y + stepYaw)
	};
	if (!std::isfinite(out.x) || !std::isfinite(out.y))
		return;

	if (std::fabs(stepPitch) > 0.0001f || std::fabs(stepYaw) > 0.0001f) {
		if (!mem.Write<Vec2>(offsets.viewAngle, out)) {
			LogRave("aimbot: failed to write view angles");
			return;
		}
	}


	TickSharedAutoFire();

	if (menu::bInstantKill && options::aimButton != 1) {
		const float targetCone = ComputeTargetConeDegrees(best.distance, best.bone);
		const bool onTarget = (angularErr <= targetCone);
		if (onTarget && TrySharedAutoFire(best.distance, 0)) {
			static auto lastFireLog = std::chrono::steady_clock::now() - std::chrono::seconds(5);
			if (now - lastFireLog >= std::chrono::seconds(1)) {
				lastFireLog = now;
				LogRave(std::format("aimbot: fire target=0x{:X} bone={} angErr={:.2f} cone={:.2f} dist={:.1f}",
					best.pawn, static_cast<int>(best.bone), angularErr, targetCone, best.distance));
			}
		}
	}

	static auto lastLog = std::chrono::steady_clock::now() - std::chrono::seconds(5);
	if (now - lastLog >= std::chrono::seconds(1)) {
		lastLog = now;
		LogRave(std::format("aim: mode=angle bone=head eye=({:.1f},{:.1f},{:.1f}) target=({:.1f},{:.1f},{:.1f}) cur=({:.2f},{:.2f}) new=({:.2f},{:.2f}) d=({:.2f},{:.2f}) screenDist={:.1f}",
			eyePos.x, eyePos.y, eyePos.z,
			targetPos.x, targetPos.y, targetPos.z,
			current.x, current.y, out.x, out.y, pitchDelta, yawDelta, best.screenDistance));
	}
}

void releaseAimbotClick() {
	ReleaseAimClick();
}

void drawFovCircle(float radius) {
	ImDrawList* drawList = ImGui::GetBackgroundDrawList();
	const ImVec2 center(offsets.windowWidth * 0.5f, offsets.windowHeight * 0.5f);
	drawList->AddCircle(center, radius, IM_COL32(255, 255, 255, 255), 48, 2.f);
}

bool getClosestBone(const std::vector<BoneJointPos>& bones, BoneJointPos& outBone) {
	bool found = false;
	float minDistance = 999999.f;

	for (const auto& bone : bones) {
		if (!bone.IsVisible)
			continue;
		if (bone.ScreenPos.x == 0.f && bone.ScreenPos.y == 0.f)
			continue;
		const float distance = getDistanceToCenter(bone.ScreenPos);
		if (distance < minDistance) {
			minDistance = distance;
			outBone = bone;
			found = true;
		}
	}
	return found;
}

AimTarget SelectBestTarget(const std::vector<AimTarget>& candidates, const Vec2& , float fovRadius) {
	AimTarget best{};
	float bestScore = 1e30f;

	for (const auto& c : candidates) {
		const float screenWeight = c.screenDistance / std::max(fovRadius, 1.f);
		const float distWeight = c.distance / 1000.f;
		const float score = screenWeight * 2.f + distWeight;
		if (score < bestScore) {
			bestScore = score;
			best = c;
		}
	}
	return best;
}
