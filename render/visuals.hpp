#pragma once
#include <string>
#include <vector>
#include <chrono>
#include <cstdint>
#include "imgui/imgui.hpp"
#include "datatypes.hpp"
#include "offsets.hpp"

bool startEsp(const Matrix& viewMatrix, game::CSplayerPawn& playerPawn, std::string& entityName, bool teammate);
void drawLines(Vec2& end, ImColor color);
void drawBox2D(Vec2& coordsHead, Vec2& coordsFeet, ImColor colorFill, ImColor colorLines);
void drawBox3D(const Matrix& viewMatrix, Vec3& playerLocationFeet, Vec3& playerLocationHead, ImColor colorLines);
void drawHealth(Vec2& coordsHead, Vec2& coordsFeet, int entityHealth);
void drawViewDirection(Vec2& coordsHead, Vec2& entityViewAngles, Vec3& entityLocationHead, const Matrix& viewMatrix, ImColor color);
void drawName(Vec2& coordsHead, std::string& entityName);
void drawSkeleton(game::CSplayerPawn& entityPawn, ImColor colorSkeleton);



bool drawTracer(const game::CSplayerPawn& playerPawn, bool teammate, const Matrix& viewMatrix);




void drawShotLine(const Matrix& viewMatrix, const Vec3& eyePos, const Vec2& viewAngles,
	const std::vector<game::CSplayerPawn*>& enemies);



void beginChamsFrame();
bool drawPlayerChams(const Matrix& viewMatrix, const game::CSplayerPawn& pawn, bool isTeammate, bool isVisible);
void endChamsFrame(const Matrix& viewMatrix);

void stopChamsWorker();






struct EntityBoneCache {
	uintptr_t pawn = 0;
	uintptr_t controller = 0;
	std::vector<BoneJointPos> bones;
	std::chrono::steady_clock::time_point lastUpdate{};
	int updateIntervalMs = 16;
	bool valid = false;
};


bool ShouldRenderEntity(const game::CSplayerPawn& pawn, const Vec3& localEye, float maxDistance);


bool UpdateBonesCached(game::CSplayerPawn& pawn, const Matrix& viewMatrix, EntityBoneCache& cache);



void PreFilterEntities(std::vector<uintptr_t>& out, game::CSplayerPawn& localPawn);

