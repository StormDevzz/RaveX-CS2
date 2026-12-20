#pragma once
#include "imgui/imgui.hpp"

namespace menu {

	inline bool bMenuVisible{ false };


	inline bool bLightTheme{ true };


	inline bool bEnableAim{ false };
	inline bool bEnableTriggerbot{ false };
	inline bool bFOV{ false };


	inline bool bAimbotVisibleCheck{ true };
	inline bool bAimbotTargetLock{ true };
	inline bool aimDynamicFOV{ false };


	inline bool bInstantKill{ true };


	inline bool bEnableAntiAim{ false };


	inline bool bEnableAutoKnife{ false };


	inline bool bEnableHitMark{ false };


	inline bool bEnableDecals{ false };
	inline bool bEnableFireEffects{ false };
	inline bool bEnableExplosionEffects{ false };
	inline bool bEnableRagdollEffects{ false };


	inline bool bEnableNoSky{ false };
	inline bool bEnableNoFog{ false };
	inline bool bEnableNoShadows{ false };
	inline bool bEnableLowPolyModels{ false };
	inline bool bEnableDisablePostProcessing{ false };
	inline bool bEnableNoRagdolls{ false };


	inline bool bToggleSound{ true };


	inline bool bEnableChams{ false };
	inline int  chamsStyle{ 0 };
	inline int  chamsPlayersMode{ 0 };
	inline bool bChamsWeapons{ false };
	inline bool bChamsBomb{ false };


	inline bool bEnableHandFov{ false };


	inline bool bEnableFreeLook{ false };


	inline bool bEnableESP{ false };
	inline int  espTeamMode{ 0 };
	inline bool bEnableTracers{ false };
	inline int  tracerTeamMode{ 0 };
	inline bool bEnableShotLine{ false };
	inline bool bEnableNoFlash{ false };
	inline bool bEnableNoSmoke{ false };
	inline bool bEnableBox2D{ true };
	inline bool bEnableBox2DFill{ false };
	inline bool bEnableBox2DLines{ true };
	inline bool bEnableLines{ false };
	inline bool bEnableBox3D{ false };
	inline bool bEnableBox3DAnim{ false };
	inline bool bEnableSkeleton{ false };
	inline bool bEnableHealth{ false };
	inline bool bEnableName{ false };
	inline bool bEnableDirection{ false };


	inline bool bEnableBHop{ false };
	inline bool bEnableStrafe{ false };


	inline bool bEnableMiscModule{ false };
	inline bool bEnableSessionTimer{ false };
	inline bool bEnableWatermark{ false };


	inline bool bEnableAutoTwerk{ false };
	inline int  crouchKey{ 0x11 };
	inline bool crouchKeyDetected{ false };


	inline bool bAutoSaveConfig{ false };
	inline std::string lastConfigName{ "default" };


	inline unsigned short bToggleButton{ 0x2d };
	inline unsigned short bEndButton{ 0x23 };


	inline float menuAnim{ 0.f };

	inline float animTriggerbot{ 0.f };
	inline float animAim{ 0.f };
	inline float animAimVisible{ 0.f };
	inline float animAimLock{ 0.f };
	inline float animAimDynFov{ 0.f };
	inline float animInstantKill{ 0.f };
	inline float animAntiAim{ 0.f };
	inline float animAutoKnife{ 0.f };
	inline float animChams{ 0.f };
	inline float animHandFov{ 0.f };
	inline float animFreeLook{ 0.f };
	inline float animESP{ 0.f };
	inline float animTracers{ 0.f };
	inline float animShotLine{ 0.f };
	inline float animNoFlash{ 0.f };
	inline float animNoSmoke{ 0.f };
	inline float animHitMark{ 0.f };
	inline float animNoSky{ 0.f };
	inline float animNoFog{ 0.f };
	inline float animNoShadows{ 0.f };
	inline float animLowPolyModels{ 0.f };
	inline float animDisablePostProcessing{ 0.f };
	inline float animNoRagdolls{ 0.f };
	inline float animBHop{ 0.f };
	inline float animStrafe{ 0.f };
	inline float animMiscModule{ 0.f };
	inline float animSessionTimer{ 0.f };
	inline float animWatermark{ 0.f };
	inline float animAutoTwerk{ 0.f };
	inline float animAutoSave{ 0.f };
	inline float triggerAnim{ 0.f };
	inline float aimAnim{ 0.f };
	inline float espAnim{ 0.f };
	inline float tracersAnim{ 0.f };
	inline float shotLineAnim{ 0.f };
	inline float noFlashAnim{ 0.f };
	inline float noSmokeAnim{ 0.f };
	inline float bhopAnim{ 0.f };
	inline float strafeAnim{ 0.f };
	inline float miscAnim{ 0.f };
	inline float twerkAnim{ 0.f };
	inline float hudAnim{ 0.f };
	inline float themeAnim{ 0.f };



	inline bool IsMenuActive() { return bMenuVisible; }
}

namespace options {
	inline ImVec4 boxes2DFillColor = ImVec4(1.0f, 0.0f, 0.0f, 0.4f);
	inline ImVec4 boxes2DLinesColor = ImVec4(1.0f, 0.0f, 0.0f, 0.4f);
	inline ImVec4 boxes2DFillColorTeam = ImVec4(0.0f, 0.0f, 1.0f, 0.4f);
	inline ImVec4 boxes2DLinesColorTeam = ImVec4(0.0f, 0.0f, 1.0f, 0.4f);

	inline ImVec4 snapLinesColorTeam = ImVec4(0.f, 0.f, 1.f, 1.f);

	inline ImVec4 boxes3DLinesColor = ImVec4(1.0f, 0.0f, 0.0f, 0.4f);
	inline ImVec4 boxes3DLinesColorTeam = ImVec4(0.0f, 0.0f, 1.0f, 0.4f);

	inline ImVec4 skeletonColor = ImVec4(1.0f, 0.0f, 0.0f, 0.4f);
	inline ImVec4 skeletonColorTeam = ImVec4(0.0f, 0.0f, 1.0f, 0.4f);

	inline ImVec4 snapLinesColor = ImVec4(1.0f, 0.0f, 0.0f, 0.4f);
	inline ImVec4 directionColor = ImVec4(1.0f, 0.0f, 0.0f, 0.4f);

	inline ImVec4 tracersColor = ImVec4(1.0f, 0.85f, 0.0f, 0.85f);
	inline ImVec4 tracersColorTeam = ImVec4(0.0f, 0.8f, 1.0f, 0.85f);
	inline ImVec4 shotLineColor = ImVec4(0.2f, 0.9f, 1.0f, 0.9f);


	inline ImVec4 chamsColorEnemy = ImVec4(1.0f, 0.22f, 0.25f, 0.58f);
	inline ImVec4 chamsColorEnemyOccluded = ImVec4(1.0f, 0.70f, 0.12f, 0.52f);
	inline ImVec4 chamsColorTeam = ImVec4(0.22f, 0.58f, 1.0f, 0.58f);
	inline ImVec4 chamsColorTeamOccluded = ImVec4(0.15f, 0.85f, 0.85f, 0.52f);
	inline ImVec4 chamsColorWeapon = ImVec4(0.35f, 1.0f, 0.45f, 0.75f);
	inline ImVec4 chamsColorBomb = ImVec4(1.0f, 0.75f, 0.1f, 0.85f);


	inline float handFov = 68.f;
	inline float handOffsetX = 0.f;
	inline float handOffsetY = 0.f;
	inline float handOffsetZ = 0.f;


	inline float freeLookDistance = 130.f;
	inline float freeLookYaw = 0.f;
	inline float freeLookPitch = 0.f;

	inline float smoothness = 1.0f;
	inline float radiusFOV = 90.f;
	inline int triggerbotDelay = 0;
	inline int aimingType = 0;
	inline int aimButton{ 0 };
	inline float box2DRounding = 2.f;


	inline int  aimBonePriority{ 3 };
	inline float aimDeadzone{ 5.f };
	inline float aimMaxDistance{ 6000.f };
	inline int  aimHitChance{ 35 };
	inline float aimMinFOVDistance{ 150.f };
	inline float aimMaxFOVDistance{ 500.f };


	inline float antiAimYawSpeed{ 180.f };
	inline float antiAimPitchOffset{ 0.f };


	inline int  autoKnifeDistance{ 300 };


	inline int kbAimbot{ 0 };
	inline int kbTriggerbot{ 0 };
	inline int kbESP{ 0 };
	inline int kbTracers{ 0 };
	inline int kbChams{ 0 };
	inline int kbHandFov{ 0 };
	inline int kbFreeLook{ 0 };
	inline int kbShotLine{ 0 };
	inline int kbNoFlash{ 0 };
	inline int kbNoSmoke{ 0 };
	inline int kbAntiAim{ 0 };
	inline int kbAutoKnife{ 0 };
	inline int kbBHop{ 0 };
	inline int kbStrafe{ 0 };
	inline int kbAutoTwerk{ 0 };
	inline int kbHitMark{ 0 };
	inline int kbFPSCounter{ 0 };
	inline int kbSessionTimer{ 0 };
	inline int kbNoSky{ 0 };
	inline int kbNoFog{ 0 };
	inline int kbNoShadows{ 0 };
	inline int kbLowPolyModels{ 0 };
	inline int kbDisablePostProcessing{ 0 };
	inline int kbNoRagdolls{ 0 };


	inline bool kbPressed[256]{ false };


	inline int autoSaveDelayMs{ 1500 };

	inline ImVec4 hitMarkColor = ImVec4(1.0f, 1.0f, 1.0f, 0.95f);
}
