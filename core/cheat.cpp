#include "cheat.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>
#include <vector>
#include <algorithm>

#include <Windows.h>

#include "aimbot.hpp"
#include "autoknife.hpp"
#include "config.hpp"
#include "datatypes.hpp"
#include "log.hpp"
#include "math_utils.hpp"
#include "memory_utils.hpp"
#include "misc.hpp"
#include "movement.hpp"
#include "offsets.hpp"
#include "options.hpp"
#include "triggerbot.hpp"
#include "visuals.hpp"
#include "norender.hpp"
#include "handfov.hpp"
#include "freelook.hpp"
#include "hud.hpp"

namespace {
	constexpr int kMaxEntities = 64;
	game::CSplayerPawn g_entityPool[kMaxEntities];

	bool IsAimKeyHeld() {
		if (options::aimButton == 1)
			return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
		if (options::aimButton == 2)
			return (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
	return true;
}



	bool IsBindPressed(int vk) {
		if (vk == 0 || vk > 255)
			return false;
		bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
		bool& prev = options::kbPressed[vk & 0xFF];
		if (down && !prev) {
			prev = true;
			return true;
		}
		if (!down)
			prev = false;
		return false;
	}


	float g_antiAimYaw = 0.f;
	auto g_antiAimLastTime = std::chrono::steady_clock::now();


	Vec2 g_shotlineAngles{ 0.f, 0.f };
	bool g_shotlineInitialized = false;


	Vec2 g_realViewAngles{ 0.f, 0.f };
	bool g_haveRealAngles = false;

	void NormalizeAngles(Vec2& angles) {
		while (angles.x > 89.f) angles.x -= 180.f;
		while (angles.x < -89.f) angles.x += 180.f;
		while (angles.y > 180.f) angles.y -= 360.f;
		while (angles.y < -180.f) angles.y += 360.f;
	}

	float NormalizeYaw(float yaw) {
		while (yaw > 180.f) yaw -= 360.f;
		while (yaw < -180.f) yaw += 360.f;
		return yaw;
	}


	Vec3 AngleForward(const Vec2& angles) {
		float pitch = angles.x * 0.01745329251f;
		float yaw = angles.y * 0.01745329251f;
		float cp = std::cos(pitch);
		float sp = std::sin(pitch);
		float cy = std::cos(yaw);
		float sy = std::sin(yaw);
		return Vec3{ cp * cy, cp * sy, -sp };
	}

	void ApplyAntiAim() {
		if (!menu::bEnableAntiAim || offsets.viewAngle == 0)
			return;

		const auto now = std::chrono::steady_clock::now();
		const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - g_antiAimLastTime).count();
		g_antiAimLastTime = now;

		const float deltaYaw = options::antiAimYawSpeed * (elapsedMs / 1000.0f);
		g_antiAimYaw += deltaYaw;
		if (g_antiAimYaw > 360.f) g_antiAimYaw -= 360.f;
		if (g_antiAimYaw < -360.f) g_antiAimYaw += 360.f;

		Vec2 fake{ std::clamp(options::antiAimPitchOffset, -89.f, 89.f), NormalizeYaw(g_antiAimYaw) };
		mem.Write<Vec2>(offsets.viewAngle, fake);
	}
}

void PlayToggleSound(bool on) {
	if (!menu::bToggleSound)
		return;
	if (on)
		Beep(900, 80);
	else
		Beep(400, 80);
}

void startCheat() {

	const bool canInput = !menu::IsMenuActive() && IsGameWindowForeground();


	game::CSplayerController localPlayerController;
	localPlayerController.controller = mem.Read<uintptr_t>(offsets.localController);

	game::CSplayerPawn localPlayerPawn;
	localPlayerPawn.pawn = offsets.localPawn != 0 ? mem.Read<uintptr_t>(offsets.localPawn) : 0;
	if (localPlayerPawn.pawn != 0) {
		localPlayerPawn.getTeamNum();
		localPlayerPawn.getViewAngles();
		localPlayerPawn.getFeetPos();
		localPlayerPawn.getPlayerHealth();
	}


	if (localPlayerPawn.pawn != 0 && offsets.viewAngle != 0) {
		Vec2 live = mem.Read<Vec2>(offsets.viewAngle);
		if (std::isfinite(live.x) && std::isfinite(live.y)) {
			g_realViewAngles = live;
			g_haveRealAngles = true;
		}
	}


	if (IsBindPressed(options::kbAimbot)) {
		menu::bEnableAim = !menu::bEnableAim;
		PlayToggleSound(menu::bEnableAim);
		config.markDirty();
		LogRave(std::format("bind: Aimbot -> {}", menu::bEnableAim ? 1 : 0));
	}
	if (IsBindPressed(options::kbTriggerbot)) {
		menu::bEnableTriggerbot = !menu::bEnableTriggerbot;
		PlayToggleSound(menu::bEnableTriggerbot);
		config.markDirty();
		LogRave(std::format("bind: Triggerbot -> {}", menu::bEnableTriggerbot ? 1 : 0));
	}
	if (IsBindPressed(options::kbESP)) {
		menu::bEnableESP = !menu::bEnableESP;
		PlayToggleSound(menu::bEnableESP);
		config.markDirty();
		LogRave(std::format("bind: ESP -> {}", menu::bEnableESP ? 1 : 0));
	}
	if (IsBindPressed(options::kbTracers)) {
		menu::bEnableTracers = !menu::bEnableTracers;
		PlayToggleSound(menu::bEnableTracers);
		config.markDirty();
		LogRave(std::format("bind: Tracers -> {}", menu::bEnableTracers ? 1 : 0));
	}
	if (IsBindPressed(options::kbChams)) {
		menu::bEnableChams = !menu::bEnableChams;
		PlayToggleSound(menu::bEnableChams);
		config.markDirty();
		LogRave(std::format("bind: Chams -> {}", menu::bEnableChams ? 1 : 0));
	}
	if (IsBindPressed(options::kbHandFov)) {
		menu::bEnableHandFov = !menu::bEnableHandFov;
		PlayToggleSound(menu::bEnableHandFov);
		config.markDirty();
		LogRave(std::format("bind: HandFov -> {}", menu::bEnableHandFov ? 1 : 0));
	}
	if (IsBindPressed(options::kbFreeLook)) {
		menu::bEnableFreeLook = !menu::bEnableFreeLook;
		PlayToggleSound(menu::bEnableFreeLook);
		config.markDirty();
		LogRave(std::format("bind: FreeLook -> {}", menu::bEnableFreeLook ? 1 : 0));
	}
	if (IsBindPressed(options::kbShotLine)) {
		menu::bEnableShotLine = !menu::bEnableShotLine;
		PlayToggleSound(menu::bEnableShotLine);
		config.markDirty();
		LogRave(std::format("bind: Shot line -> {}", menu::bEnableShotLine ? 1 : 0));
	}
	if (IsBindPressed(options::kbNoFlash)) {
		menu::bEnableNoFlash = !menu::bEnableNoFlash;
		PlayToggleSound(menu::bEnableNoFlash);
		config.markDirty();
		LogRave(std::format("bind: NoFlash -> {}", menu::bEnableNoFlash ? 1 : 0));
	}
	if (IsBindPressed(options::kbNoSmoke)) {
		menu::bEnableNoSmoke = !menu::bEnableNoSmoke;
		PlayToggleSound(menu::bEnableNoSmoke);
		config.markDirty();
		LogRave(std::format("bind: NoSmoke -> {}", menu::bEnableNoSmoke ? 1 : 0));
	}
	if (IsBindPressed(options::kbAntiAim)) {
		menu::bEnableAntiAim = !menu::bEnableAntiAim;
		PlayToggleSound(menu::bEnableAntiAim);
		config.markDirty();
		LogRave(std::format("bind: AntiAim -> {}", menu::bEnableAntiAim ? 1 : 0));
	}
	if (IsBindPressed(options::kbAutoKnife)) {
		menu::bEnableAutoKnife = !menu::bEnableAutoKnife;
		PlayToggleSound(menu::bEnableAutoKnife);
		config.markDirty();
		LogRave(std::format("bind: AutoKnife -> {}", menu::bEnableAutoKnife ? 1 : 0));
	}
	if (IsBindPressed(options::kbBHop)) {
		menu::bEnableBHop = !menu::bEnableBHop;
		PlayToggleSound(menu::bEnableBHop);
		config.markDirty();
		LogRave(std::format("bind: BHop -> {}", menu::bEnableBHop ? 1 : 0));
	}
	if (IsBindPressed(options::kbStrafe)) {
		menu::bEnableStrafe = !menu::bEnableStrafe;
		PlayToggleSound(menu::bEnableStrafe);
		config.markDirty();
		LogRave(std::format("bind: Strafe -> {}", menu::bEnableStrafe ? 1 : 0));
	}
	if (IsBindPressed(options::kbAutoTwerk)) {
		menu::bEnableAutoTwerk = !menu::bEnableAutoTwerk;
		PlayToggleSound(menu::bEnableAutoTwerk);
		config.markDirty();
		LogRave(std::format("bind: AutoTwerk -> {}", menu::bEnableAutoTwerk ? 1 : 0));
	}
	if (IsBindPressed(options::kbHitMark)) {
		menu::bEnableHitMark = !menu::bEnableHitMark;
		PlayToggleSound(menu::bEnableHitMark);
		config.markDirty();
		LogRave(std::format("bind: HitMark -> {}", menu::bEnableHitMark ? 1 : 0));
	}
	if (IsBindPressed(options::kbFPSCounter)) {
		menu::bEnableMiscModule = !menu::bEnableMiscModule;
		PlayToggleSound(menu::bEnableMiscModule);
		config.markDirty();
		LogRave(std::format("bind: FPS counter -> {}", menu::bEnableMiscModule ? 1 : 0));
	}
	if (IsBindPressed(options::kbSessionTimer)) {
		menu::bEnableSessionTimer = !menu::bEnableSessionTimer;
		PlayToggleSound(menu::bEnableSessionTimer);
		config.markDirty();
		LogRave(std::format("bind: Session timer -> {}", menu::bEnableSessionTimer ? 1 : 0));
	}
	if (IsBindPressed(options::kbNoSky)) {
		menu::bEnableNoSky = !menu::bEnableNoSky;
		PlayToggleSound(menu::bEnableNoSky);
		config.markDirty();
		LogRave(std::format("bind: NoSky -> {}", menu::bEnableNoSky ? 1 : 0));
	}
	if (IsBindPressed(options::kbNoFog)) {
		menu::bEnableNoFog = !menu::bEnableNoFog;
		PlayToggleSound(menu::bEnableNoFog);
		config.markDirty();
		LogRave(std::format("bind: NoFog -> {}", menu::bEnableNoFog ? 1 : 0));
	}
	if (IsBindPressed(options::kbNoShadows)) {
		menu::bEnableNoShadows = !menu::bEnableNoShadows;
		PlayToggleSound(menu::bEnableNoShadows);
		config.markDirty();
		LogRave(std::format("bind: NoShadows -> {}", menu::bEnableNoShadows ? 1 : 0));
	}
	if (IsBindPressed(options::kbLowPolyModels)) {
		menu::bEnableLowPolyModels = !menu::bEnableLowPolyModels;
		PlayToggleSound(menu::bEnableLowPolyModels);
		config.markDirty();
		LogRave(std::format("bind: LowPolyModels -> {}", menu::bEnableLowPolyModels ? 1 : 0));
	}
	if (IsBindPressed(options::kbDisablePostProcessing)) {
		menu::bEnableDisablePostProcessing = !menu::bEnableDisablePostProcessing;
		PlayToggleSound(menu::bEnableDisablePostProcessing);
		config.markDirty();
		LogRave(std::format("bind: DisablePostProcessing -> {}", menu::bEnableDisablePostProcessing ? 1 : 0));
	}
	if (IsBindPressed(options::kbNoRagdolls)) {
		menu::bEnableNoRagdolls = !menu::bEnableNoRagdolls;
		PlayToggleSound(menu::bEnableNoRagdolls);
		config.markDirty();
		LogRave(std::format("bind: NoRagdolls -> {}", menu::bEnableNoRagdolls ? 1 : 0));
	}


	applyNoSmoke();
	if (localPlayerPawn.pawn != 0)
		applyNoFlash(localPlayerPawn.pawn);
	applyNoRender();
	applyHandFov();
	applyFreeLook(localPlayerPawn.pawn, localPlayerPawn.playerHealth);
	beginChamsFrame();

	updateHitMark(localPlayerPawn);


	if (canInput && menu::bEnableAntiAim)
		ApplyAntiAim();


	const bool anyModule = menu::bEnableAim || menu::bEnableTriggerbot || menu::bEnableESP || menu::bEnableTracers ||
		menu::bEnableShotLine || menu::bEnableNoFlash || menu::bEnableNoSmoke || menu::bEnableBHop || menu::bEnableStrafe ||
		menu::bEnableAntiAim || menu::bEnableAutoKnife || menu::bEnableNoSky || menu::bEnableNoFog ||
		menu::bEnableNoShadows || menu::bEnableLowPolyModels || menu::bEnableDisablePostProcessing ||
		menu::bEnableNoRagdolls || menu::bEnableHitMark || menu::bEnableMiscModule || menu::bEnableSessionTimer ||
		menu::bEnableAutoTwerk || menu::bEnableChams;
	static auto lastGateLog = std::chrono::steady_clock::now() - std::chrono::seconds(5);
	const auto gateNow = std::chrono::steady_clock::now();
	if (anyModule && gateNow - lastGateLog >= std::chrono::seconds(1)) {
		lastGateLog = gateNow;
		LogRave(std::format("gate: canInput={} menu={} fg={} aim={} tb={} esp={} tr={} ch={} sl={} nf={} ns={} bhop={} strafe={} aa={} ak={} nr={} nf2={} ns2={} lp={} pp={} nd={} hm={} fps={} st={} tw={} pawn=0x{:X} hp={} team={}",
			canInput ? 1 : 0, menu::IsMenuActive() ? 1 : 0, GetForegroundDebugInfo(),
			menu::bEnableAim ? 1 : 0, menu::bEnableTriggerbot ? 1 : 0, menu::bEnableESP ? 1 : 0,
			menu::bEnableTracers ? 1 : 0, menu::bEnableChams ? 1 : 0, menu::bEnableShotLine ? 1 : 0,
			menu::bEnableNoFlash ? 1 : 0, menu::bEnableNoSmoke ? 1 : 0,
			menu::bEnableBHop ? 1 : 0, menu::bEnableStrafe ? 1 : 0,
			menu::bEnableAntiAim ? 1 : 0, menu::bEnableAutoKnife ? 1 : 0,
			menu::bEnableNoSky ? 1 : 0, menu::bEnableNoFog ? 1 : 0, menu::bEnableNoShadows ? 1 : 0,
			menu::bEnableLowPolyModels ? 1 : 0, menu::bEnableDisablePostProcessing ? 1 : 0,
			menu::bEnableNoRagdolls ? 1 : 0, menu::bEnableHitMark ? 1 : 0,
			menu::bEnableMiscModule ? 1 : 0, menu::bEnableSessionTimer ? 1 : 0, menu::bEnableAutoTwerk ? 1 : 0,
			static_cast<uintptr_t>(localPlayerPawn.pawn), localPlayerPawn.playerHealth, localPlayerPawn.teamNum));
	}

	const bool localPawnValid = localPlayerPawn.pawn != 0;
	if (!localPawnValid) {
		updateSessionTimer(0, false);
		stopAutoTwerk();
		stopBhop();
		stopStrafe();
	}


	int localControllerIdx = 0;
	if (localPawnValid && localPlayerController.controller != 0 &&
		(menu::bEnableChams || menu::bEnableAim || menu::bEnableTriggerbot)) {
		for (short i = 1; i < kMaxEntities; ++i) {
			game::CSplayerController probe;
			probe.num = i;
			if (probe.getController() == localPlayerController.controller) {
				localControllerIdx = i;
				break;
			}
		}
	}

	if (localPawnValid) {
		updateSessionTimer(localPlayerPawn.pawn, localPlayerPawn.playerHealth > 0);

		updateCrouchKeyDetection();

		if (menu::bEnableAutoTwerk && canInput)
			startAutoTwerk();
		else
			stopAutoTwerk();


		const bool movementAllowed = canInput && localPlayerPawn.playerHealth > 0;
		if (movementAllowed && menu::bEnableBHop)
			startBhop(localPlayerPawn.pawn);
		else
			stopBhop();
		if (movementAllowed && menu::bEnableStrafe)
			startStrafe(localPlayerPawn.pawn);
		else
			stopStrafe();

		if (canInput && menu::bEnableTriggerbot)
			startTriggerbot(localPlayerPawn, localControllerIdx);
		else
			releaseTriggerbotClick();

		if (canInput && menu::bEnableAutoKnife)
			startAutoKnife(localPlayerPawn);

		if (canInput && menu::bFOV)
			drawFovCircle(options::radiusFOV);
	}

	const bool wantEsp = menu::bEnableESP;
	const bool wantChams = menu::bEnableChams;
	const bool wantTracers = menu::bEnableTracers;
	const bool wantShotLine = menu::bEnableShotLine;
	const bool wantAim = menu::bEnableAim && canInput && IsAimKeyHeld() && localPawnValid;
	if (!wantEsp && !wantChams && !wantTracers && !wantShotLine && !wantAim)
		return;
	if (!localPawnValid)
		return;


	Matrix viewMatrix = mem.Read<Matrix>(offsets.viewMatrix);

	int espCandidates = 0;
	int espDrawn = 0;
	int espBones = 0;
	int chamsDrawn = 0;
	int tracerDrawn = 0;
	static std::vector<game::CSplayerPawn*> enemyPawns;
	enemyPawns.clear();
	enemyPawns.reserve(kMaxEntities);

	constexpr float kMaxEspDistance = 1500.f;

	for (short i = 1; i < kMaxEntities; ++i) {
		game::CSplayerController entityController;
		entityController.num = i;
		if (entityController.getController() == 0)
			continue;


		const uint32_t pawnHandle = static_cast<uint32_t>(entityController.get_CSPlayerPawn());
		if (pawnHandle == 0 || pawnHandle == 0xFFFFFFFF)
			continue;

		game::CSplayerPawn& entityPawn = g_entityPool[i];
		entityPawn.value = pawnHandle;
		entityPawn.pawn = 0;
		entityPawn.BonePosList.clear();
		if (entityPawn.getPawn() == 0)
			continue;
		if (entityPawn.pawn == localPlayerPawn.pawn)
			continue;

		entityPawn.getPlayerHealth();
		if (entityPawn.playerHealth <= 0)
			continue;

		entityPawn.getTeamNum();
		const bool isTeammate = entityPawn.teamNum == localPlayerPawn.teamNum;
		const bool isEnemy = !isTeammate;

		entityPawn.getFeetPos();

		const bool entityFeetOk = entityPawn.feetValid;
		const bool localFeetOk = localPlayerPawn.feetValid;
		float distToEntity = 1.0e9f;
		if (entityFeetOk) {
			if (localFeetOk) {
				const float dx = localPlayerPawn.feetPos.x - entityPawn.feetPos.x;
				const float dy = localPlayerPawn.feetPos.y - entityPawn.feetPos.y;
				const float dz = localPlayerPawn.feetPos.z - entityPawn.feetPos.z;
				distToEntity = std::sqrt(dx * dx + dy * dy + dz * dz);
			}
			else {
				distToEntity = 0.f;
			}
		}

		if (wantEsp || wantChams || wantTracers) {
			entityPawn.updateBones(viewMatrix);
			espBones = std::max(espBones, static_cast<int>(entityPawn.BonePosList.size()));
		}
		entityPawn.getHeadPos();

		if (wantChams) {
			entityPawn.getSpotted();
			bool isVisible = false;
			if (localControllerIdx > 0 && localControllerIdx <= 64)
				isVisible = (entityPawn.spotted & (1ULL << (localControllerIdx - 1))) != 0;
			else
				isVisible = (entityPawn.spotted != 0);
			if (drawPlayerChams(viewMatrix, entityPawn, isTeammate, isVisible))
				++chamsDrawn;
		}

		if (wantTracers && drawTracer(entityPawn, isTeammate, viewMatrix))
			++tracerDrawn;

		if (wantShotLine && isEnemy)
			enemyPawns.push_back(&entityPawn);

		if (wantEsp && entityFeetOk && distToEntity <= kMaxEspDistance) {
			++espCandidates;
			if (menu::bEnableName)
				entityController.getName();
			else
				entityController.name.clear();
			entityPawn.getSpotted();
			entityPawn.getViewAngles();
			if (startEsp(viewMatrix, entityPawn, entityController.name, isTeammate))
				++espDrawn;
		}
	}

	if (wantChams) {
		endChamsFrame(viewMatrix);
		static auto lastChamsLog = std::chrono::steady_clock::now() - std::chrono::seconds(5);
		const auto chamsNow = std::chrono::steady_clock::now();
		if (chamsNow - lastChamsLog >= std::chrono::seconds(2)) {
			lastChamsLog = chamsNow;
			LogRave(std::format("chams: drawn={} localCtrlIdx={} mode={}",
				chamsDrawn, localControllerIdx, menu::chamsPlayersMode));
		}
	}

	if (wantEsp) {
		static auto lastEspLog = std::chrono::steady_clock::now() - std::chrono::seconds(5);
		const auto espNow = std::chrono::steady_clock::now();
		if (espNow - lastEspLog >= std::chrono::seconds(1)) {
			lastEspLog = espNow;
			LogRave(std::format("esp: candidates={} drawn={} bones={} localTeam={} mode={}",
				espCandidates, espDrawn, espBones, localPlayerPawn.teamNum, menu::espTeamMode));
		}
	}

	if (wantTracers) {
		static auto lastTracerLog = std::chrono::steady_clock::now() - std::chrono::seconds(5);
		const auto tracerNow = std::chrono::steady_clock::now();
		if (tracerNow - lastTracerLog >= std::chrono::seconds(1)) {
			lastTracerLog = tracerNow;
			LogRave(std::format("tracers: drawn={} bones={} localTeam={} mode={}",
				tracerDrawn, espBones, localPlayerPawn.teamNum, menu::tracerTeamMode));
		}
	}

	if (wantShotLine && localPlayerPawn.playerHealth > 0) {
		const Vec3 eyePos = localPlayerPawn.getEyePos();
		Vec2 viewAngles = localPlayerPawn.viewAngles;
		if (offsets.viewAngle != 0) {
			const Vec2 liveAngles = mem.Read<Vec2>(offsets.viewAngle);
			if (std::isfinite(liveAngles.x) && std::isfinite(liveAngles.y) && std::fabs(liveAngles.x) <= 90.f) {
				if (!g_shotlineInitialized) {
					g_shotlineAngles = liveAngles;
					g_shotlineInitialized = true;
				}

				const float dt = ImGui::GetIO().DeltaTime;
				const float smooth = 500.f;
				g_shotlineAngles.x += (liveAngles.x - g_shotlineAngles.x) * std::min(dt * smooth, 1.f);
				g_shotlineAngles.y += NormalizeYaw(liveAngles.y - g_shotlineAngles.y) * std::min(dt * smooth, 1.f);
				viewAngles = g_shotlineAngles;
			}
		}
		drawShotLine(viewMatrix, eyePos, viewAngles, enemyPawns);
	}

	if (wantAim)
		startAimbot(localPlayerPawn, viewMatrix, localControllerIdx);
}
