#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <Windows.h>

#include "datatypes.hpp"

namespace game {

	struct ClientFieldOffsets {
		uintptr_t teamNum{};
		uintptr_t health{};
		uintptr_t gameSceneNode{};
		uintptr_t spottedState{};
		uintptr_t spottedByMask{};
		uintptr_t oldOrigin{};
		uintptr_t eyeAngles{};
		uintptr_t idEntIndex{};
		uintptr_t modelState{};
		uintptr_t playerPawnHandle{};
		uintptr_t playerName{};
		uintptr_t movementServices{};
		uintptr_t ducked{};
		uintptr_t fovSensitivityAdjust{};


		uintptr_t viewOffset{};
		uintptr_t flags{};
		uintptr_t flashBangTime{};
		uintptr_t flashOverlayAlpha{};
		uintptr_t flashMaxAlpha{};
		uintptr_t flashDuration{};
		uintptr_t entityIdentity{};
		uintptr_t designerName{};
		uintptr_t smokeDidEffect{};



		uintptr_t sceneNodeAbsOrigin{};
		uintptr_t aimPunchServices{};
		uintptr_t aimPunchShotsFired{};
		uintptr_t aimPunchIsScoped{};
		uintptr_t aimPunchPredictable{};
		uintptr_t aimPunchUnpredictable{};
		uintptr_t aimPunchPredictTick{};
		uintptr_t aimPunchUnpredictTick{};


		uintptr_t glow{};
		uintptr_t glowType{};
		uintptr_t glowTeam{};
		uintptr_t glowRange{};
		uintptr_t glowRangeMin{};
		uintptr_t glowColorOverride{};
		uintptr_t glowTime{};
		uintptr_t glowStartTime{};
		uintptr_t glowEligible{};
		uintptr_t glowing{};
		uintptr_t fGlowColor{};

		uintptr_t timeOfLastInjury{};
		uintptr_t killedByHeadshot{};
		uintptr_t lastKillerIndex{};
		uintptr_t clrRender{};
		uintptr_t renderMode{};
		uintptr_t renderFX{};
		uintptr_t ownerEntity{};
		uintptr_t absVelocity{};
	};

	class baseOffsets {
	public:
		int windowHeight{};
		int windowWidth{};

		uintptr_t clientDll{};
		uintptr_t engineDll{};

		uintptr_t entityList{};
		uintptr_t viewMatrix{};
		uintptr_t viewAngle{};
		uintptr_t csgoInput{};
		uintptr_t localController{};
		uintptr_t localPawn{};
		uintptr_t sensitivity{};
		uintptr_t sensitivityValue{};


		uintptr_t conVarFogEnable{};
		uintptr_t conVarFogOverride{};
		uintptr_t conVarPostProcess{};
		uintptr_t conVarShadows{};
		uintptr_t conVarCSM{};
		uintptr_t conVarRagdoll{};
		uintptr_t conVarPhysRagdoll{};
		uintptr_t conVarSky{};
		uintptr_t conVarLOD{};

		ClientFieldOffsets fields{};


		bool initialize();
		uintptr_t getEntityByIndex(uint32_t index) const;


		uintptr_t FindConVar(const char* name);
		uintptr_t ConVarValueOffset() const noexcept;
		bool GetConVarFloat(uintptr_t convar, float& outValue) const;
		bool GetConVarInt(uintptr_t convar, int& outValue) const;
		bool SetConVarFloat(uintptr_t convar, float value) const;
		bool SetConVarInt(uintptr_t convar, int value) const;
	};

	class CSplayerController {
	public:
		int num{};
		uintptr_t controller{ 0 };
		std::string name;

		uintptr_t getController();
		uintptr_t get_CSPlayerPawn();
		std::string getName();
	};

	class CSplayerPawn {
	public:
		uintptr_t value{}, pawn{};
		uintptr_t getPawn();

		int playerHealth{ 0 };
		int getPlayerHealth();

		Vec3 feetPos{}, headPos{}, eyePos{};
		bool feetValid{ false };
		bool headValid{ false };
		bool eyeValid{ false };
		Vec3 getFeetPos();
		Vec3 getHeadPos();
		Vec3 getEyePos();

		uint32_t flags{ 0 };
		uint32_t getFlags();

		Vec2 viewAngles{};
		Vec2 getViewAngles();

		int teamNum{ 0 };
		int getTeamNum();

		int crossHairID{ 0 };
		int getCrosshairEntityId();

		uint64_t spotted{ 0 };
		uint64_t getSpotted();

		std::vector<BoneJointPos> BonePosList;
		bool updateBones(const Matrix& viewMatrix);
	};

	bool isLocalCrouching();
}

inline game::baseOffsets offsets;

enum BONEINDEX : DWORD
{
	head = 6,
	neck_0 = 5,
	spine_1 = 4,
	spine_2 = 2,
	pelvis = 0,
	arm_upper_L = 8,
	arm_lower_L = 9,
	hand_L = 10,
	arm_upper_R = 13,
	arm_lower_R = 14,
	hand_R = 15,
	leg_upper_L = 22,
	leg_lower_L = 23,
	ankle_L = 24,
	leg_upper_R = 25,
	leg_lower_R = 26,
	ankle_R = 27,
};
