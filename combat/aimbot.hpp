#pragma once
#include <vector>
#include <chrono>
#include <cstdint>

#include "datatypes.hpp"
#include "offsets.hpp"

enum class AimBone : int {
	Head = 0,
	Neck = 1,
	Chest = 2,
	Smart = 3,
};

struct AimTarget {
	uintptr_t pawn = 0;
	uintptr_t controller = 0;
	Vec3 bonePos{};
	Vec2 screenPos{};
	float distance = 0.f;
	float screenDistance = 0.f;
	int teamNum = 0;
	int health = 0;
	bool visible = false;
	AimBone bone = AimBone::Head;
};


void startAimbot(game::CSplayerPawn& localPlayerPawn, const Matrix& viewMatrix, int localControllerIdx = 0);
void drawFovCircle(float radius);
void releaseAimbotClick();
void releaseAllClicks();


Vec3 PredictHeadPosition(uintptr_t localPawn, uintptr_t targetPawn, const Vec3& headPos);

float ComputeHeadConeDegrees(float distance3D);
float ComputeTargetConeDegrees(float distance3D, AimBone bone);

bool PickAimBone(const game::CSplayerPawn& pawn, AimBone priority, Vec3& outBonePos, Vec2& outScreenPos, AimBone& outPickedBone, const Matrix& viewMatrix);

bool TrySharedAutoFire(float distance3D, DWORD minDelayMs);
void TickSharedAutoFire();
void ReleaseSharedAutoFire();


bool getClosestBone(const std::vector<BoneJointPos>& bones, BoneJointPos& outBone);


AimTarget SelectBestTarget(const std::vector<AimTarget>& candidates, const Vec2& crosshair, float fovRadius);


bool CanSeeTarget(const Vec3& eyePos, const Vec3& targetPos, uintptr_t targetPawn, int localControllerIdx = 0);


float EstimateHitChance(float distance3D, AimBone bone);


bool GetHeadPosition(const game::CSplayerPawn& pawn, Vec3& outHead);


bool ComputeAimAngles(const Vec3& eyePos, const Vec3& targetPos, float& outPitch, float& outYaw);


void ApplyRecoilCompensation(uintptr_t localPawn, float& pitch, float& yaw);
